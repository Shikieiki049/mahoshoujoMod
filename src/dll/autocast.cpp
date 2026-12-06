// DredMod: automatic casting and cast sequences, for any incantation the player has learned (vanilla or mod).
//  - Auto Cast key: the next spell you cast is not cast but switched to "auto" (or back). Auto spells are cast
//    by themselves whenever an enemy is in range, the spell is off cooldown and energy is above
//    AutoCast.MinEnergy %; they are aimed at the nearest enemy.
//  - Record Sequence key: the following spells you cast are recorded instead of cast (up to 8); press it again
//    to keep the list. Play Sequence key: the list is cast in order, SequenceGap frames apart, aimed at the mouse
//    (or the nearest enemy to it); a spell still on cooldown is skipped.
// Casting goes through the game's own ShoutIncantation(caster, -4, ability, rank), the path of a key press, so
// energy, corruption, spell power and the mod's cooldowns all apply. Vanilla spells have no cooldown on that
// path: this module keeps one per spell (Ability_Data field 21, at least MinInterval frames).
// The lists are the player's (DredMod\keys.ini [AutoCast]), not a save's.
#include "gml.h"
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "MinHook.h"
extern std::string g_modDir;
void* GirlPlayer(); RValue* InstVar(void* inst, int slot); int InstId(void* inst);
const char* ModText(const char* key, const char* fallback);
void* NearestEnemy(float x, float y, float r); float PosX(void*); float PosY(void*);
bool MouseRoom(double* x, double* y);
bool GmlDrawAvailable(); void GuiVisibleRect(double*, double*, double*, double*);
void DrawText(double x, double y, const char* s, double scale, int col, double alpha);
void DrawAlpha(double a); void DrawAlign(int h, int v); void DrawSetFont(int id); int HudFont(bool cjk);
int MgCooldownFrames(int ab, int* total);

enum { V_CLASS = 485, V_ENERGY = 698, V_ENERGYMAX = 705, G_CLASS = 35, G_ABIL = 20, G_PAUSED = 151, MAXAB = 512, MAXSEQ = 8 };
static bool s_auto[MAXAB];
static std::vector<int> s_seq, s_rec;
static int s_mode;            // 0 normal, 1 choosing an auto spell, 2 recording a sequence
static int s_playPos = -1, s_playWait, s_playHeld;   // s_playHeld: frames the current spell waited for its cooldown
static unsigned s_frame;
static unsigned s_last[MAXAB];   // frame of our last cast per spell (+1)
static bool s_calling;           // our own ShoutIncantation call
static double c_minEnergy = 20, c_range = 7 * 16, c_gap = 12, c_minInterval = 60;
static std::string s_msg; static DWORD s_msgAt;

static std::string Ini() { return g_modDir + "keys.ini"; }
static void Say(const std::string& m) { s_msg = m; s_msgAt = GetTickCount(); Log("AUTO: %s", m.c_str()); }
static std::string AbName(int ab) { const char* n = GGetStr(G_ABIL, 1, ab); return n && *n ? n : "#" + std::to_string(ab); }
static bool IsToggle(int ab) { extern bool KitIsToggle(int); return ab == 315 || ab == 318 || ab == 320 || ab == 338 || ab == 341 || ab == 342 || ab == 343 || KitIsToggle(ab); }

static void Save() {
    std::string a, q;
    for (int i = 0; i < MAXAB; i++) if (s_auto[i]) a += std::to_string(i) + " ";
    for (int v : s_seq) q += std::to_string(v) + " ";
    WritePrivateProfileStringA("AutoCast", "Auto", a.c_str(), Ini().c_str());
    WritePrivateProfileStringA("AutoCast", "Sequence", q.c_str(), Ini().c_str());
}
static void LoadList(const char* key, std::vector<int>& out) {
    char b[512] = {}; GetPrivateProfileStringA("AutoCast", key, "", b, sizeof b, Ini().c_str());
    out.clear(); for (char* t = strtok(b, " ,"); t; t = strtok(nullptr, " ,")) { int v = atoi(t); if (v > 0 && v < MAXAB) out.push_back(v); }
}
static double Cfg(const char* k, const char* def) {
    char b[32]; GetPrivateProfileStringA("AutoCast", k, def, b, sizeof b, (g_modDir + "config.ini").c_str()); return atof(b);
}
void AutoCastInit() {
    std::vector<int> a; LoadList("Auto", a); for (int v : a) s_auto[v] = true;
    LoadList("Sequence", s_seq); if (s_seq.size() > MAXSEQ) s_seq.resize(MAXSEQ);
    c_minEnergy = Cfg("MinEnergy", "20"); c_range = Cfg("RangeTiles", "7") * 16; c_gap = Cfg("SequenceGap", "12"); c_minInterval = Cfg("MinInterval", "65");
    Log("AUTO: %d auto spells, sequence of %d", (int)a.size(), (int)s_seq.size());
}

// the player's rank in a spell (0 = not learned): its class row in Class, slot from Class_Data fields 8-10
static int Rank(void* p, int ab) {
    RValue* v = p ? InstVar(p, V_CLASS) : nullptr;
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) return 0;
    for (int r = 0; r < v->arr->numRows; r++) {
        ArrayRow* row = &v->arr->rows[r];
        if (row->length < 1 || (row->arr[0].kind & 0xFFFFFF) != VALUE_REAL) continue;
        int cls = (int)row->arr[0].real;
        for (int s = 0; s < 3; s++) if ((int)GGetReal(G_CLASS, 8 + s, cls, -1) == ab) {
            int rk = row->length > s + 1 && (row->arr[s + 1].kind & 0xFFFFFF) == VALUE_REAL ? (int)row->arr[s + 1].real : 0;
            return r == 0 && rk < 1 ? 1 : rk;   // race abilities have no ranks
        }
    }
    return 0;
}
static double EnergyPct(void* p) {
    RValue* e = InstVar(p, V_ENERGY); RValue* m = InstVar(p, V_ENERGYMAX);
    if (!e || !m || (e->kind & 0xFFFFFF) != VALUE_REAL || (m->kind & 0xFFFFFF) != VALUE_REAL || m->real <= 0) return 0;
    return e->real * 100 / m->real;
}
static bool Ready(int ab) {
    if (MgCooldownFrames(ab, nullptr) > 0) return false;
    int cd = (int)GGetReal(G_ABIL, 21, ab, 0) + 5; if (cd < c_minInterval) cd = (int)c_minInterval;   // +5: a cast exactly on the frame was refused
    return !s_last[ab] || s_frame + 1 - s_last[ab] >= (unsigned)cd;
}

// aim override for our casts (AimPoint, getTrueMouseX/Y): the target's position
static bool s_aimOn; static float s_aimX, s_aimY;
static bool s_aimForce;   // autotest "aimrat": aim stays on a point until turned off
void AutoAimForce(bool on, float x, float y) { s_aimForce = on; s_aimOn = on; s_aimX = x; s_aimY = y; }
bool AutoAim(float* x, float* y) { if (!s_aimOn) return false; *x = s_aimX; *y = s_aimY; return true; }

typedef RValue* (__cdecl* Gml)(void*, void*, RValue*, int, RValue**);
static Gml s_shout;
static bool Cast(void* p, int ab, void* target) {
    int rk = Rank(p, ab);
    if (rk <= 0 || !s_shout) return false;
    if (target) { s_aimOn = true; s_aimX = PosX(target); s_aimY = PosY(target); }
    RValue a[4] = {}, r = {}; RValue* aa[4]; double v[4] = {(double)InstId(p), -4, (double)ab, (double)rk};
    for (int i = 0; i < 4; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; }
    RValue* en = InstVar(p, V_ENERGY);
    DLog("AUTO: shout %d rank %d, energy %.1f, target %d", ab, rk, en && (en->kind & 0xFFFFFF) == VALUE_REAL ? en->real : -1.0, target ? InstId(target) : -4);
    s_calling = true; s_shout(p, p, &r, 4, aa); s_calling = false; s_aimOn = s_aimForce;
    FreeValue(&r);
    s_last[ab] = s_frame + 1;
    return true;
}

// ShoutIncantation hook (main.cpp): true = the player's cast was taken by a mode (not cast)
bool AutoCastIntercept(int casterId, int ab) {
    void* p = GirlPlayer();
    if (s_calling || !p || casterId != InstId(p) || ab <= 0 || ab >= MAXAB) return false;
    if (s_mode == 1) {
        s_mode = 0;
        if (IsToggle(ab)) { Say(AbName(ab) + ModText("auto_notoggle", ": a toggle cannot be automatic")); return true; }
        s_auto[ab] = !s_auto[ab]; Save();
        Say(AbName(ab) + (s_auto[ab] ? ModText("auto_on", ": automatic") : ModText("auto_off", ": manual")));
        return true;
    }
    if (s_mode == 2) {
        if (s_rec.size() < MAXSEQ) { s_rec.push_back(ab); Say(ModText("seq_added", "Sequence ") + std::to_string(s_rec.size()) + ": " + AbName(ab)); }
        return true;
    }
    s_last[ab] = s_frame + 1;   // a key cast counts for the auto interval too
    return false;
}

// the three keys (girlkeys.cpp)
void AutoKey(int which) {
    if (!GirlPlayer()) return;
    if (which == 0) {
        s_mode = s_mode == 1 ? 0 : 1;
        Say(s_mode == 1 ? ModText("auto_pick", "Cast the spell to switch to automatic / manual") : ModText("auto_cancel", "Cancelled"));
    } else if (which == 1) {
        if (s_mode != 2) { s_mode = 2; s_rec.clear(); Say(ModText("seq_rec", "Recording: cast the spells in order, then press the key again")); }
        else { s_mode = 0; if (!s_rec.empty()) { s_seq = s_rec; Save(); }
            std::string m = ModText("seq_saved", "Sequence saved: "); for (size_t i = 0; i < s_seq.size(); i++) m += (i ? " > " : "") + AbName(s_seq[i]);
            Say(s_rec.empty() ? std::string(ModText("seq_empty", "Nothing recorded, sequence kept")) : m); }
    } else if (which == 2) {
        if (s_seq.empty()) { Say(ModText("seq_none", "No sequence recorded")); return; }
        if (s_playPos >= 0) { s_playPos = -1; Say(ModText("seq_stop", "Sequence stopped")); return; }   // a second press stops it
        s_playPos = 0; s_playWait = 0; s_playHeld = 0;
    }
}

// every player step (girl.cpp GirlPlayerStep)
extern RValue* GlobalSlot(int);
static bool Paused() { RValue* v = GlobalSlot(G_PAUSED); return v && (v->kind & 0xFFFFFF) == VALUE_REAL && v->real != 0; }
void AutoCastTick(void* p) {
    if (!p || Paused()) return;   // the game's (tactical) pause: casts would be refused; the cooldown clock stops too
    s_frame++;
    if (s_playPos >= 0) {
        if (s_playWait > 0) s_playWait--;
        else if (s_playPos >= (int)s_seq.size()) s_playPos = -1;
        else {
            int ab = s_seq[s_playPos];
            if (!Ready(ab) && ++s_playHeld < 120) return;   // wait up to 2 s for its cooldown, then skip it
            s_playPos++;
            double mx, my; void* t = nullptr;
            if (MouseRoom(&mx, &my)) t = NearestEnemy((float)mx, (float)my, 48);   // an enemy right under the mouse
            extern bool KitToggleOn(int);
            if (KitToggleOn(ab)) DLog("AUTO: sequence %d skipped (toggle already on)", ab);   // never switch a running toggle off
            else if (!Ready(ab)) DLog("AUTO: sequence %d skipped (cooldown)", ab);
            else if (!Cast(p, ab, t)) DLog("AUTO: sequence %d not learned", ab);
            s_playWait = (int)c_gap; s_playHeld = 0;
        }
        return;
    }
    if (s_mode || s_frame % 10) return;
    if (EnergyPct(p) < c_minEnergy) return;
    extern void* NearestVisibleEnemy(float, float, float); extern bool MgPierces(int);
    void* t = NearestEnemy(PosX(p), PosY(p), (float)c_range);   // anyone in range (spells that go through walls)
    void* tv = NearestVisibleEnemy(PosX(p), PosY(p), (float)c_range);   // someone in sight (all the others)
    if (!t) return;
    for (int ab = 1; ab < MAXAB; ab++) if (s_auto[ab] && Ready(ab) && Rank(p, ab) > 0 && (tv || MgPierces(ab))) {
        if (!MgPierces(ab)) t = tv;
        Cast(p, ab, t); DLog("AUTO: %d cast at the nearest enemy", ab);
        return;   // one spell per check
    }
}

// Camera Draw GUI End: the message and the automatic spells, top left under the gauge
void AutoCastGui() {
    if (!GmlDrawAvailable() || !GirlPlayer()) return;
    double x0 = 0, y0 = 0, w = 1280, h = 720; GuiVisibleRect(&x0, &y0, &w, &h);
    if (x0 < 0) { w += x0; x0 = 0; } if (y0 < 0) y0 = 0;
    double u = w / 1280.0;
    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(0, 0);
    std::string list;
    for (int i = 1; i < MAXAB; i++) if (s_auto[i]) list += (list.empty() ? "" : ", ") + AbName(i);
    if (!list.empty()) DrawText(x0 + 15 * u, y0 + 48 * u, (ModText("auto_list", "Auto: ") + list).c_str(), u, 0xA0E0FF, 0.9);
    const char* mode = s_mode == 1 ? ModText("auto_mode", "[choose an auto spell]") : s_mode == 2 ? ModText("seq_mode", "[recording sequence]") : nullptr;
    if (mode) DrawText(x0 + 15 * u, y0 + 62 * u, mode, u, 0x80FFFF, 1);
    DWORD age = GetTickCount() - s_msgAt;
    if (!s_msg.empty() && age < 3000) {
        DrawAlign(1, 0);
        DrawText(x0 + w / 2, y0 + 90 * u, s_msg.c_str(), 1.5 * u, 0xFFFFFF, age > 2500 ? (3000 - age) / 500.0 : 1);
        DrawAlign(0, 0);
    }
    DrawAlpha(1);
}

// getTrueMouseX / Y (vanilla spells aim with them): the target's position during our casts
static Gml o_tmx, o_tmy;
static RValue* __cdecl h_tmx(void* s, void* o, RValue* r, int n, RValue** a) { if (s_aimOn && r) { r->kind = VALUE_REAL; r->real = s_aimX; return r; } return o_tmx(s, o, r, n, a); }
static RValue* __cdecl h_tmy(void* s, void* o, RValue* r, int n, RValue** a) { if (s_aimOn && r) { r->kind = VALUE_REAL; r->real = s_aimY; return r; } return o_tmy(s, o, r, n, a); }
void AutoCastHookInit() {
    s_shout = (Gml)FindScript("gml_Script_ShoutIncantation");   // calling it runs our hook (main.cpp), which arms mod casts
    void* x = FindScript("gml_Script_getTrueMouseX"); void* y = FindScript("gml_Script_getTrueMouseY");
    bool ok = x && y && MH_CreateHook(x, (void*)h_tmx, (void**)&o_tmx) == MH_OK && MH_EnableHook(x) == MH_OK
                     && MH_CreateHook(y, (void*)h_tmy, (void**)&o_tmy) == MH_OK && MH_EnableHook(y) == MH_OK;
    Log("AUTO: shout %s, mouse aim hooks %s", s_shout ? "ok" : "missing", ok ? "ok" : "unavailable");
    AutoCastInit();
}
