// DredMod: class-tree layout. DrawClassAndChildren(classId, x, y, expanded) draws a class box and, recursively,
// every class whose prerequisite (field 18) is it; it returns the extra height used by the children.
// The Witch / Half-Witch pair belongs to no single branch: while the Magical Girl subtree is drawn their field 18
// is cleared (nobody draws them), then they are drawn in the free space under the Magical Girl box (left column)
// with their real prerequisite back in place, so the box, hover text and learning work as usual.
// Note: only the top-level calls (from the HUD) go through this hook; the recursive calls inside the script use
// an internal convention and are left alone.
#include "gml.h"
#include <string>
#include <vector>
#include "MinHook.h"
#include <stdio.h>
#include <windows.h>
#include <string.h>
#include <initializer_list>

extern int WitchClassId(), HalfWitchClassId(), NanohaClassId();
enum { G_CLASS = 35 };
static GmlScript o_DCC, o_DLCB;
static double Num(RValue* v) { return v && (v->kind & 0xFFFFFF) == VALUE_REAL ? v->real : -9999; }
static bool s_inside;
// ---- six-slot cards (design v2): mod classes with a second row get a taller box, its three kit icons below ----
// The tree adds 43 per box (two `addsd xmm0, [43.0]` + one `add [esp+0x240], 43` for integer values). Those operands
// are pointed at s_pitch / patched while the Magical Girl subtree is drawn, so only that subtree grows.
enum { KIT_ROW = 19 };
static double s_pitch = 43.0;
static unsigned char* s_pitchImm;   // imm8 of the integer add (nullptr: not patched)
static bool s_pitchOk, s_inMg;
static void SetPitch(double v) {
    if (!s_pitchOk) return;
    s_pitch = v;
    if (s_pitchImm && *s_pitchImm != (unsigned char)v) { DWORD o; VirtualProtect(s_pitchImm, 1, PAGE_EXECUTE_READWRITE, &o); *s_pitchImm = (unsigned char)v; VirtualProtect(s_pitchImm, 1, o, &o); }
}
static void PitchInit() {
    unsigned char* a = (unsigned char*)(g_base + 0xA41186 - 0x400000); unsigned char* b = (unsigned char*)(g_base + 0xA412A9 - 0x400000);
    unsigned char* c = (unsigned char*)(g_base + 0xA4116E - 0x400000);
    static const unsigned char add[8] = {0xf2, 0x0f, 0x58, 0x05, 0x38, 0xe5, 0x1a, 0x01}, addi[8] = {0x83, 0x84, 0x24, 0x40, 0x02, 0x00, 0x00, 0x2b};
    unsigned char want[8]; memcpy(want, add, 8); unsigned va = 0x11ae538 - 0x400000 + g_base; memcpy(want + 4, &va, 4);
    if (memcmp(a, want, 8) || memcmp(b, want, 8) || memcmp(c, addi, 8)) { Log("TREE: pitch sites differ -> cards stay 3 icons"); return; }
    double* np = &s_pitch;
    for (unsigned char* p : {a, b}) { DWORD o; VirtualProtect(p + 4, 4, PAGE_EXECUTE_READWRITE, &o); memcpy(p + 4, &np, 4); VirtualProtect(p + 4, 4, o, &o); }
    s_pitchImm = c + 7; s_pitchOk = true;
    Log("TREE: box pitch patched (3+3 cards)");
}
extern int CompanionOf(int mainCls);
static std::string g_treeTip; static int g_treeTipOn;
// GUI pass (Camera Draw GUI): the hovered kit ability's tooltip, wrapped, next to the mouse
void TreeTipGui() {
    if (g_treeTipOn <= 0) return;
    g_treeTipOn--;
    extern bool MouseGui(double*, double*); extern double GuiWidth(); extern double GuiHeight();
    extern void DrawRect(double, double, double, double, int, bool); extern void DrawText(double, double, const char*, double, int, double);
    extern void DrawAlpha(double); extern void DrawAlign(int, int); extern void DrawSetFont(int); extern int HudFont(bool);
    double mx, my; if (!MouseGui(&mx, &my)) return;
    double W = GuiWidth(), H = GuiHeight(), u = W / 1280.0;
    // split on '#', then wrap each piece at ~24 glyphs (a CJK glyph counts 1, ASCII half)
    std::vector<std::string> lines; const std::string& t = g_treeTip; size_t i = 0;
    while (i <= t.size()) {
        size_t e = t.find('#', i); if (e == std::string::npos) e = t.size();
        std::string seg = t.substr(i, e - i), cur; double w = 0;
        for (size_t j = 0; j < seg.size();) {
            unsigned char c = seg[j]; int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
            cur += seg.substr(j, n); w += n == 1 ? 0.5 : 1; j += n;
            if (w >= 24 && j < seg.size()) { lines.push_back(cur); cur.clear(); w = 0; }
        }
        lines.push_back(cur); i = e + 1;
    }
    bool cj = false; for (unsigned char c : t) if (c >= 0x80) { cj = true; break; }
    DrawSetFont(HudFont(cj)); DrawAlign(0, 0);
    double ts = (cj ? 1.2 : 0.8) * u, lh = (cj ? 13 : 11) * u, bw = 300 * u, bh = lines.size() * lh + 8 * u;
    double bx = mx + 16 * u, by = my + 16 * u;
    if (bx + bw > W) bx = mx - bw - 8 * u;
    if (by + bh > H) by = H - bh - 2;
    DrawAlpha(0.9); DrawRect(bx, by, bx + bw, by + bh, 0x141014, false);
    DrawAlpha(1); DrawRect(bx, by, bx + bw, by + bh, 0xC0A0B0, true);
    double ly = by + 4 * u;
    for (size_t k = 0; k < lines.size(); k++) { DrawText(bx + 5 * u, ly, lines[k].c_str(), ts, k == 0 ? 0x80E0FF : 0xFFFFFF, 1); ly += lh; }
}
// DrawLearningClassBox(class, x, y): logs its arguments once per class (layout research), then the kit row
static RValue* __cdecl h_DLCB(void* self, void* other, RValue* res, int argc, RValue** args) {
    RValue* r = o_DLCB(self, other, res, argc, args);
    if (argc < 3) return r;
    static int logged; if (logged < 3) { logged++; Log("TREE: DLCB argc %d: %g %g %g", argc, Num(args[0]), Num(args[1]), Num(args[2])); }
    int cls = (int)Num(args[0]); int comp = cls > 0 ? CompanionOf(cls) : -1;
    if (comp < 0 || !s_pitchOk || s_pitch < 43 + KIT_ROW) return r;
    extern void DrawSpriteExt(void*, int, int, double, double, double, double, double, int, double); extern void DrawRect(double, double, double, double, int, bool);
    extern bool PlayerOwnsClass(int);
    double x = Num(args[1]), y = Num(args[2]);
    { static int n; if (n < 12) { n++; Log("TREE: kit row for %d (kit %d) at %g,%g", cls, comp, x, y); } }
    bool own = PlayerOwnsClass(cls); double al = own ? 1.0 : 0.45;
    DrawRect(x, y + 40, x + 57, y + 40 + KIT_ROW - 1, 0x141014, false);
    DrawRect(x, y + 40, x + 57, y + 40 + KIT_ROW - 1, own ? 0xFFFFFF : 0x505050, true);
    for (int k = 0; k < 3; k++) {
        int ab = (int)GGetReal(G_CLASS, 8 + k, comp, -1); if (ab < 0) continue;
        int spr = (int)GGetReal(20, 10, ab, -1), fr = (int)GGetReal(20, 11, ab, 0);
        DrawSpriteExt(self, spr, fr, x + 1.5 + k * 19, y + 41.5, 1, 1, 0, 0xFFFFFF, al);
        // hover: the game's own ability tooltip (GenerateAbilityTooltip(ability, rank, x, y, w, h, column, slot) registers the zone)
        {   static GmlScript gat = (GmlScript)FindScript("gml_Script_GenerateAbilityTooltip");
            extern int PlayerClassSlotRank(int cls, int slot);
            if (gat) { RValue a[8] = {}, rr = {}; RValue* aa[8];
                double v[8] = {(double)ab, (double)PlayerClassSlotRank(comp, k), x + 1.5 + k * 19, y + 41.5, 16, 16, 0, (double)k};
                for (int i = 0; i < 8; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; }
                gat(self, other, &rr, 8, aa); FreeValue(&rr); }
        }
    }
    return r;
}

static RValue* __cdecl h_DCC(void* self, void* other, RValue* res, int argc, RValue** args) {
    int mg = NanohaClassId(), w = WitchClassId(), hw = HalfWitchClassId();
    if (s_inside || argc != 4 || mg <= 0 || (int)Num(args[0]) != mg || (w <= 0 && hw <= 0)) { if (!s_inMg) SetPitch(43); return o_DCC(self, other, res, argc, args); }   // (the recursive calls come here too)
    SetPitch(43 + KIT_ROW); s_inMg = true;
    double x = Num(args[1]), y = Num(args[2]);
    double pw = w > 0 ? GGetReal(G_CLASS, 18, w) : 0, ph = hw > 0 ? GGetReal(G_CLASS, 18, hw) : 0;
    if (w > 0) GSetReal(G_CLASS, 18, w, -1);
    if (hw > 0) GSetReal(G_CLASS, 18, hw, -1);
    RValue* r = o_DCC(self, other, res, argc, args);
    s_inMg = false;
    double used = Num(res);
    if (w > 0) GSetReal(G_CLASS, 18, w, pw);
    if (hw > 0) GSetReal(G_CLASS, 18, hw, ph);
    // the two boxes under Magical Girl: box pitch 48 (measured from the base-class list)
    s_inside = true;
    double yy = y + 13 + s_pitch;
    const int cs[2] = {w, hw};
    for (int c : cs) {
        if (c <= 0) continue;
        // the box column is x + 69 * rank (field 17): draw it as rank 0 so it sits in the left column under Magical Girl
        double rk = GGetReal(G_CLASS, 17, c);
        GSetReal(G_CLASS, 17, c, 0);
        RValue a[4] = {}, rr = {};
        a[0].real = c; a[1].real = x; a[2].real = yy; a[3].real = 0;
        for (auto& v : a) v.kind = VALUE_REAL;
        RValue* aa[4] = {&a[0], &a[1], &a[2], &a[3]};
        o_DCC(self, other, &rr, 4, aa);
        GSetReal(G_CLASS, 17, c, rk);
        yy += s_pitch + 5;
    }
    s_inside = false;
    SetPitch(43);
    // make room if the Magical Girl subtree is shorter than the two boxes
    double need = yy - y - 48;
    if (res && (res->kind & 0xFFFFFF) == VALUE_REAL && used < need) res->real = need;
    return r;
}
extern std::string g_modDir;
// research: what the tooltip scripts get
static void LogArgs(const char* nm, int c, RValue** a, RValue* r) {
    static int n; if (n > 40) return; n++;
    char b[900]; int m = snprintf(b, sizeof b, "TIP: %s argc %d:", nm, c);
    for (int i = 0; i < c && m < 800; i++) { int k = a[i]->kind & 0xFFFFFF;
        if (k == VALUE_REAL) m += snprintf(b + m, sizeof b - m, " [%g]", a[i]->real);
        else if (k == VALUE_STRING && a[i]->str && a[i]->str->str) m += snprintf(b + m, sizeof b - m, " '%.60s'", a[i]->str->str);
        else m += snprintf(b + m, sizeof b - m, " k%d", k); }
    if (r) { int k = r->kind & 0xFFFFFF; if (k == VALUE_STRING && r->str && r->str->str) m += snprintf(b + m, sizeof b - m, " -> '%.120s'", r->str->str); else if (k == VALUE_REAL) m += snprintf(b + m, sizeof b - m, " -> %g", r->real); else m += snprintf(b + m, sizeof b - m, " -> k%d", k); }
    Log("%s", b);
}
static GmlScript o_GAT, o_TZ, o_FT;
static RValue* __cdecl h_GAT(void* s, void* o, RValue* r, int c, RValue** a) { RValue* x = o_GAT(s, o, r, c, a); LogArgs("GenerateAbilityTooltip", c, a, x); return x; }
static RValue* __cdecl h_TZ(void* s, void* o, RValue* r, int c, RValue** a) { RValue* x = o_TZ(s, o, r, c, a); static int t; if (++t % 30 == 0) LogArgs("TooltipZone", c, a, x); return x; }
static RValue* __cdecl h_FT(void* s, void* o, RValue* r, int c, RValue** a) { RValue* x = o_FT(s, o, r, c, a); LogArgs("ForceTooltip", c, a, x); return x; }
void TreeInit() {
    if (GetFileAttributesA((g_modDir + "tipresearch.txt").c_str()) != INVALID_FILE_ATTRIBUTES) {
        void* t; if ((t = FindScript("gml_Script_GenerateAbilityTooltip"))) { MH_CreateHook(t, (void*)h_GAT, (void**)&o_GAT); MH_EnableHook(t); }
        if ((t = FindScript("gml_Script_TooltipZone"))) { MH_CreateHook(t, (void*)h_TZ, (void**)&o_TZ); MH_EnableHook(t); }
        if ((t = FindScript("gml_Script_ForceTooltip"))) { MH_CreateHook(t, (void*)h_FT, (void**)&o_FT); MH_EnableHook(t); }
    }
    void* p = FindScript("gml_Script_DrawClassAndChildren");
    if (!p || MH_CreateHook(p, (void*)h_DCC, (void**)&o_DCC) != MH_OK || MH_EnableHook(p) != MH_OK) { Log("TREE: hook failed -> vanilla layout"); return; }
    Log("TREE: hook ok");
    PitchInit();
    void* q = FindScript("gml_Script_DrawLearningClassBox");
    if (!q || MH_CreateHook(q, (void*)h_DLCB, (void**)&o_DLCB) != MH_OK || MH_EnableHook(q) != MH_OK) Log("TREE: card hook failed");
}
