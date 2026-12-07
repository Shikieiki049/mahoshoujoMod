// DredMod: key bindings (Dress Up, Show Equipment, and the Auto Cast / Record / Play Sequence keys of autocast.cpp)
// DredMod: two key bindings on the game's own Key Bindings page (Options), for any character:
//   Dress Up        - cycle the body look (own body, the plain girl, the costumes of owned magical-girl classes)
//   Show Equipment  - draw worn armour over a girl look or not
// The page is drawn by Menu Draw GUI (gml_Object_Menu_Draw_73) while OptionsAlpha (Menu variable 1165) is above
// zero; its seven key buttons and the "quick controls" text end at y ~500 (1280x720 GUI), so our two buttons go
// below, in the same style. Click a button, then press a key (Esc or a right click clears it). The keys are kept
// in DredMod\keys.ini (they belong to the player, not to a save) and polled from the player's Step (girl.cpp).
#include "gml.h"
#include <windows.h>
#include <stdio.h>
#include <string>
#include "MinHook.h"
RValue* InstVar(void* inst, int slot);
extern std::string g_modDir;
const char* ModText(const char* key, const char* fallback);
bool InputAvailable(); bool KeyPressed(int vk); void KeyClear(int vk); bool MousePressed(int btn); void MouseClear(int btn);
bool MouseGui(double* x, double* y);
void DrawRect(double x1, double y1, double x2, double y2, int col, bool outline);
void DrawText(double x, double y, const char* s, double scale, int col, double alpha);
void DrawAlpha(double a); void DrawAlign(int h, int v); void DrawSetFont(int id); int HudFont(bool cjk);
bool GmlDrawAvailable();
bool GirlDressUp(); bool GirlGearToggle();

enum { V_OPTALPHA = 1165, V_DRAWX = 670, V_DRAWY = 672, N = 6 };
static double s_ox = 0, s_oy = 0;   // the menu's DrawX / DrawY: Menu Draw End (event 73) draws in room coordinates from there
static int s_key[N] = {-1, -1, -1, -1, -1, -1};
static int s_binding = -1;   // button waiting for a key
static const char* kIni[N] = {"DressKey", "GearKey", "AutoCastKey", "SeqRecordKey", "SeqPlayKey", "FormKey"};
static const char* kLabel[N][2] = {{"key_dress", "Dress Up"}, {"key_gear", "Equipment"}, {"key_auto", "Auto Cast"}, {"key_seqrec", "Record"}, {"key_seqplay", "Sequence"}, {"key_form", "Weapon Form"}};
void AutoKey(int which);

static std::string Ini() { return g_modDir + "keys.ini"; }
static void LoadKeys() { for (int i = 0; i < N; i++) s_key[i] = (int)GetPrivateProfileIntA("Girl", kIni[i], -1, Ini().c_str()); }
static void SaveKey(int i) { char b[16]; snprintf(b, sizeof b, "%d", s_key[i]); WritePrivateProfileStringA("Girl", kIni[i], b, Ini().c_str()); }

// the game's own key names ("Space", "Tab", "W"...)
static GmlScript s_keyToString;
static std::string KeyName(void* self, int vk) {
    if (vk <= 0) return ModText("key_none", "None");
    if (s_keyToString) {
        RValue a = {}, r = {}; a.kind = VALUE_REAL; a.real = vk; RValue* aa[1] = {&a};
        s_keyToString(self, self, &r, 1, aa);
        if ((r.kind & 0xFFFFFF) == VALUE_STRING && r.str && r.str->str && *r.str->str) { std::string s = r.str->str; FreeValue(&r); return s; }
        FreeValue(&r);
    }
    char b[16]; snprintf(b, sizeof b, "#%d", vk); return b;
}

// in-game, every step of the player character
void GirlKeysTick() {
    if (!InputAvailable() || s_binding >= 0) return;
    if (s_key[0] > 0 && KeyPressed(s_key[0])) { Log("KEYS: dress up key"); GirlDressUp(); }
    if (s_key[1] > 0 && KeyPressed(s_key[1])) { Log("KEYS: show equipment key"); GirlGearToggle(); }
    for (int i = 2; i < 5; i++) if (s_key[i] > 0 && KeyPressed(s_key[i])) { Log("KEYS: %s", kIni[i]); AutoKey(i - 2); }
    if (s_key[5] > 0 && KeyPressed(s_key[5])) { extern void WpnCycleForm(); Log("KEYS: weapon form key"); WpnCycleForm(); }
}

// ---- the two buttons on the Key Bindings page ----
static const double BX = 87, BY = 548, BW = 104, BH = 104, STEP = 128;   // same size / spacing as the game's buttons
static void Button(void* self, int i, double a, bool hover, unsigned tick) {
    double x = s_ox + BX + i * STEP, y = s_oy + BY;
    int edge = hover || s_binding == i ? 0xF0F0F0 : 0xB4ACA0;   // BGR, the game's grey-blue frame
    DrawAlpha(0.55 * a); DrawRect(x, y, x + BW, y + BH, 0x1A1614, false);
    DrawAlpha(a);
    DrawRect(x + 3, y + 3, x + BW - 3, y + BH - 3, edge, true);
    DrawRect(x + 4, y + 4, x + BW - 4, y + BH - 4, edge, true);
    for (int cx = 0; cx < 2; cx++) for (int cy = 0; cy < 2; cy++) {   // the little corner squares
        double px = x + cx * (BW - 7), py = y + cy * (BH - 7);
        DrawRect(px, py, px + 7, py + 7, 0x1A1614, false); DrawRect(px, py, px + 7, py + 7, edge, true);
    }
    DrawAlign(1, 1);
    const char* name = ModText(kLabel[i][0], kLabel[i][1]);
    DrawText(x + BW / 2, y + 30, name, 1.5, 0xFFFFFF, a);
    if (s_binding == i) { if ((tick / 20) % 2 == 0) DrawText(x + BW / 2, y + 72, ModText("key_press", "Press a key"), 1.5, 0x80E0FF, a); }
    else DrawText(x + BW / 2, y + 72, KeyName(self, s_key[i]).c_str(), 1.5, 0xFFFFFF, a);
}
typedef void (__cdecl* EventFn)(void* self, void* other);
static EventFn o_MenuDraw;
static double s_alpha; static DWORD s_alphaAt;   // OptionsAlpha of the Menu, read in its Draw End
static void __cdecl h_MenuDraw(void* self, void* other) {
    o_MenuDraw(self, other);
    { extern void SpireNoteMenu(void*); SpireNoteMenu(self); }
    RValue* oa = self ? InstVar(self, V_OPTALPHA) : nullptr;
    s_alpha = oa && (oa->kind & 0xFFFFFF) == VALUE_REAL ? oa->real : 0; s_alphaAt = GetTickCount();
}
// Camera Draw GUI End (magic.cpp h_CamGui): GUI coordinates, the same 1280x720 layout as the menu
void GirlKeysGui(void* self) {
    double a = GetTickCount() - s_alphaAt < 200 ? s_alpha : 0;
    if (a <= 0.02) { s_binding = -1; return; }
    if (a > 1) a = 1;
    if (!GmlDrawAvailable() || !InputAvailable()) return;
    static unsigned tick; tick++;
    double mx = -1, my = -1; MouseGui(&mx, &my);
    if (tick % 600 == 1) DLog("KEYS: drawing the buttons (alpha %.2f, mouse %.0f,%.0f)", a, mx, my);
    int over = -1;
    for (int i = 0; i < N; i++) { double x = BX + i * STEP; if (mx >= x && mx < x + BW && my >= BY && my < BY + BH) over = i; }
    // input: waiting for a key, or a click on a button
    if (s_binding >= 0) {
        if (MousePressed(2) || KeyPressed(27)) { s_key[s_binding] = -1; SaveKey(s_binding); Log("KEYS: %s cleared", kIni[s_binding]); s_binding = -1; MouseClear(2); KeyClear(27); }
        else if (MousePressed(1)) { s_binding = -1; MouseClear(1); }
        else for (int vk = 8; vk < 255; vk++) {
            if (vk == 27 || !KeyPressed(vk)) continue;
            s_key[s_binding] = vk; SaveKey(s_binding); Log("KEYS: %s = %d", kIni[s_binding], vk);
            s_binding = -1; KeyClear(vk); break;
        }
    } else if (over >= 0 && MousePressed(1)) { s_binding = over; MouseClear(1); Log("KEYS: binding %s", kIni[over]); }
    else if (over >= 0 && MousePressed(2)) { s_key[over] = -1; SaveKey(over); MouseClear(2); Log("KEYS: %s cleared", kIni[over]); }
    // drawing
    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(0, 0);
    DrawText(128, BY - 30, ModText("key_title", "Magical girl:"), 1.5, 0xFFFFFF, a);
    for (int i = 0; i < N; i++) Button(self, i, a, over == i, tick);
    DrawAlign(0, 0); DrawAlpha(1);
}

void GirlKeysBind(int i) { s_binding = i >= 0 && i < N ? i : -1; Log("KEYS: binding %d (test)", s_binding); }   // autotest
void GirlKeysInit() {
    LoadKeys();
    s_keyToString = (GmlScript)FindScript("gml_Script_key_to_string");
    void* m = FindScript("gml_Object_Menu_Draw_73");
    bool ok = m && MH_CreateHook(m, (void*)h_MenuDraw, (void**)&o_MenuDraw) == MH_OK && MH_EnableHook(m) == MH_OK;
    Log("KEYS: key bindings page %s (dress %d, equipment %d, auto %d, record %d, sequence %d)", ok ? "ok" : "unavailable", s_key[0], s_key[1], s_key[2], s_key[3], s_key[4]);
    extern void AutoCastHookInit(); AutoCastHookInit();
}
