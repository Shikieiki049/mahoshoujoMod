// DredMod debug test hotkeys (active when DredMod\debug.txt or autotest.txt exists).
// F8: spawn a rat next to the player.  F9: spawn a rat and cast Divine Buster at it.
// F10: spawn a rat and cast Divine Shooter at it.  The test rat's Health is logged as hits land.
#include "gml.h"
#include <math.h>
#include "MinHook.h"
#include <windows.h>
#include <string>
#include <string.h>
#include <stdio.h>

extern std::string g_modDir;
extern void* FindScript(const char* name);
void* PlayerInst();
RValue* InstVar(void* inst, int slot);
void DebugArmCast(double caster, int ability);
void* g_lastCreatedChar; int g_captureCreate;
void* g_dbgTarget;
int g_logCreate, g_dbgTargetId;
int g_dbgForceClass;   // F7: pretend the player owns Witch (110) / Half-Witch (111) for the Damage hook
typedef void (__cdecl* EventFn)(void* self, void* other);
static EventFn o_TCStep;
static GmlScript s_createRat, s_beam, s_missile, s_solid;
int g_createCount;   // instances created while g_logCreate is set
static bool s_prev[256];
static int s_watch;   // frames left to log test-rat health
static bool s_incantation = true;   // CastAt: call with the 4 incantation arguments
int g_castNoTarget; int g_castPower = 10; int g_castRank = 1;   // autotest 'notarget 1': pass noone (-4) as target -> the path that pays energy

enum { V_HEALTH = 861 };
static bool Pressed(int vk) {
    bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool edge = down && !s_prev[vk]; s_prev[vk] = down;
    return edge;
}
int InstId(void* inst) { return *(int*)((char*)inst + 0x78); }
double HealthOf(void* inst) {
    RValue* v = inst ? InstVar(inst, V_HEALTH) : nullptr;
    return (v && (v->kind & 0xFFFFFF) == VALUE_REAL) ? v->real : -1;
}
static bool Solid(float x, float y) {
    if (!s_solid) return false;
    RValue a[2] = {}, res = {}; a[0].real = x; a[1].real = y; a[0].kind = a[1].kind = VALUE_REAL;
    RValue* args[2] = {&a[0], &a[1]};
    RValue* r = s_solid(PlayerInst(), PlayerInst(), &res, 2, args);
    return r && (r->kind & 0xFFFFFF) == VALUE_REAL && r->real != 0;
}
// first of 8 directions (preferred one first) where the spot and the halfway point are not solid
static bool FreeSpot(float px, float py, float dist, float* ox, float* oy) {
    static const float d[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{0.7f,0.7f},{-0.7f,0.7f},{0.7f,-0.7f},{-0.7f,-0.7f}};
    for (auto& v : d) {
        float x = px + v[0] * dist, y = py + v[1] * dist;
        bool s1 = Solid(x, y), s2 = Solid(px + v[0] * dist / 2, py + v[1] * dist / 2);
        DLog("DEBUG: spot %.0f,%.0f solid %d/%d (player %.0f,%.0f solid %d)", x, y, (int)s1, (int)s2, px, py, (int)Solid(px, py));
        if (!s1 && !s2) { *ox = x; *oy = y; return true; }
    }
    return false;
}
static void* SpawnRatAt(float x, float y);
// autotest "ratspot": 1 = the next rats stand behind a wall (out of the player's sight), 2 = in sight, 0 = default
int g_ratSpot, g_aimRat;
static bool OpenSpot(float x, float y) { return !Solid(x, y) && !Solid(x + 6, y) && !Solid(x - 6, y) && !Solid(x, y - 6) && !Solid(x, y + 4); }
static bool SightSpot(float px, float py, bool hidden, float* ox, float* oy) {
    extern bool LosClear(float, float, float, float);
    for (float dist = 4 * 16; dist <= 10 * 16; dist += 16)
        for (int a = 0; a < 24; a++) {
            float x = px + cosf(a * 0.2618f) * dist, y = py + sinf(a * 0.2618f) * dist;
            if (!OpenSpot(x, y)) continue;
            if (LosClear(px, py - 6, x, y - 6) != hidden) { *ox = x; *oy = y; Log("DEBUG: %s spot %.0f,%.0f (%.0f px away)", hidden ? "hidden" : "visible", x, y, dist); return true; }
        }
    return false;
}
static void* SpawnRat(float dx) {
    void* p = PlayerInst();
    if (!p) return nullptr;
    float px = *(float*)((char*)p + 0xB4), py = *(float*)((char*)p + 0xB8), x, y;
    if (g_ratSpot && SightSpot(px, py, g_ratSpot == 1, &x, &y)) return SpawnRatAt(x, y);
    if (!FreeSpot(px, py, dx < 0 ? -dx : dx, &x, &y)) { x = px + dx; y = py; Log("DEBUG: no free spot around player, solid(player)=%d", (int)Solid(px, py)); }
    return SpawnRatAt(x, y);
}
static void* SpawnRatAt(float x, float y) {
    void* p = PlayerInst();
    if (!s_createRat || !p) return nullptr;
    float dx = 0;
    RValue a[2] = {}, res = {};
    a[0].real = x + dx; a[0].kind = VALUE_REAL;
    a[1].real = y; a[1].kind = VALUE_REAL;
    RValue* args[2] = {&a[0], &a[1]};
    g_lastCreatedChar = nullptr;
    g_captureCreate = 1;
    s_createRat(p, p, &res, 2, args);
    g_captureCreate = 0;
    Log("DEBUG: CreateRat returned kind %d value %.0f", res.kind & 0xFFFFFF, res.real);
    void* rat = g_lastCreatedChar;
    extern int g_ratHp;   // autotest 'rathp N': a sturdy rat so a whole spell's damage is counted
    if (rat && g_ratHp > 0) for (int sl : {861, 862}) if (RValue* h = InstVar(rat, sl)) { h->kind = VALUE_REAL; h->real = g_ratHp; }
    Log("DEBUG: rat %p (id %d) at %.0f,%.0f, Health %.2f", rat, rat ? InstId(rat) : -1, x + dx, y, HealthOf(rat));
    return rat;
}
void* DebugSpawnRat() { return SpawnRat(40.f); }
static void CastAt(GmlScript fn, int ability, const char* what) {
    void* p = PlayerInst();
    void* rat = SpawnRat(40.f);
    if (!fn || !p || !rat) { Log("DEBUG: %s test aborted", what); return; }
    g_dbgTarget = rat; g_dbgTargetId = InstId(rat); s_watch = 150;
    RValue a[6] = {}, res = {};
    a[0].real = InstId(p); a[1].real = g_castNoTarget ? -4 : (ability == 304 || ability == 196 || ability == 307) ? InstId(p) : InstId(rat);   /* shields go on yourself */ a[2].real = g_castRank; a[3].real = g_castPower;
    a[4].real = *(float*)((char*)rat + 0xB4); a[5].real = *(float*)((char*)rat + 0xB8);
    for (auto& v : a) v.kind = VALUE_REAL;
    RValue* args[6] = {&a[0], &a[1], &a[2], &a[3], &a[4], &a[5]};
    extern int g_aimRat; extern void AutoAimForce(bool, float, float);
    if (g_aimRat) AutoAimForce(true, (float)a[4].real, (float)a[5].real - 6);
    DebugArmCast(a[0].real, ability);
    // incantations take (caster, target, rank, power); a 5th argument makes them skip ExpendEnergy
    // (scroll/book casts pay elsewhere), so only Ability_* scripts get the extra target x/y
    fn(p, p, &res, s_incantation ? 4 : 6, args);
    Log("DEBUG: cast %s at rat id %d", what, InstId(rat));
}
// F11: next mod ability, F4: same one again. Calls the ability's own script (Ability_Data[19])
// the way CastAt does, with a fresh rat as the target, and logs what happened.
void* ScriptByIndex(int i, const char** name);
static const int kTest[] = {303, 306, 307, 308, 309, 310, 311, 312, 313, 314, 315, 316, 317, 318, 319, 320};
static int s_testIdx = -1;
bool CastAbility(int id) {
    const char* sn = "?";
    void* fn = ScriptByIndex((int)GGetReal(20, 19, id, -1), &sn);
    // only incantations share the (caster, target, rank, power) call; Ability_* scripts (dash, berserk,
    // blood buff...) take other arguments and can hang the game when called like this
    if (!fn || strncmp(sn, "gml_Script_Incantation_", 23) != 0) { Log("ABTEST %d skipped: %s is not an incantation", id, sn); return false; }
    const char* key = GGetStr(20, 0, id);
    double hp0 = HealthOf(PlayerInst());
    Log("ABTEST %d %s -> %s (player Health %.2f)", id, key ? key : "?", sn, hp0);
    g_logCreate = 1; g_createCount = 0;   // log every instance the cast creates
    CastAt((GmlScript)fn, id, key ? key : "?");
    g_logCreate = 0;
    return true;
}
static void CastTest() { CastAbility(kTest[s_testIdx]); }
void DebugProbe() {   // class rows + eligibility of every mod class
    if (!PlayerInst()) return;
    for (int id = 35; id < 120; id++) {   // per-level stat bonus fields 40-47 (CON DEF ENG STR DEX SPD INT CHM)
        char b[256]; int m = snprintf(b, sizeof b, "DEBUG: lvl %d %s:", id, GGetStr(35, 0, id) ? GGetStr(35, 0, id) : "?");
        bool any = false;
        for (int f = 40; f < 48; f++) { const RValue* v = GGet(35, f, id); double x = (v && (v->kind & 0xFFFFFF) == VALUE_REAL) ? v->real : 0; if (x) any = true; m += snprintf(b + m, sizeof b - m, " %g", x); }
        if (any) Log("%s", b);
    }
    static GmlScript elig = (GmlScript)FindScript("gml_Script_EligableForClass");
    RValue* cls = InstVar(PlayerInst(), 485);
    if (cls && (cls->kind & 0xFFFFFF) == VALUE_ARRAY && cls->arr)
        for (int r = 0; r < cls->arr->numRows; r++) {
            ArrayRow* row = &cls->arr->rows[r];
            Log("DEBUG: Class[%d] = %g (ranks %g %g %g)", r, row->length > 0 ? row->arr[0].real : -1, row->length > 1 ? row->arr[1].real : -1, row->length > 2 ? row->arr[2].real : -1, row->length > 3 ? row->arr[3].real : -1);
        }
    for (int c : {63, 108, 109, 110, 111, 112, 113}) {
        RValue a[4] = {}, res = {};
        a[0].real = InstId(PlayerInst()); a[1].real = c; a[2].real = 1; a[3].real = 0;
        for (auto& v : a) v.kind = VALUE_REAL;
        RValue* args[4] = {&a[0], &a[1], &a[2], &a[3]};
        RValue* r = elig ? elig(PlayerInst(), PlayerInst(), &res, 4, args) : nullptr;
        Log("DEBUG: Eligable(%d) = %g", c, r ? r->real : -999.0);
    }
}
void DebugFillExp() {   // fill both experience bars -> level up + class learning
    if (!PlayerInst()) return;
    RValue* b = InstVar(PlayerInst(), 348); RValue* bm = InstVar(PlayerInst(), 349);
    RValue* gx = InstVar(PlayerInst(), 838); RValue* gn = InstVar(PlayerInst(), 839);
    if (b && bm && (bm->kind & 0xFFFFFF) == VALUE_REAL) { b->kind = VALUE_REAL; b->real = bm->real; }
    if (gx && gn && (gn->kind & 0xFFFFFF) == VALUE_REAL) { gx->kind = VALUE_REAL; gx->real = gn->real; }
    Log("DEBUG: experience filled (blue max %.0f, green need %.0f)", bm ? bm->real : -1, gn ? gn->real : -1);
}
static void __cdecl h_TCStep(void* self, void* other) {
    o_TCStep(self, other);
    if (Pressed(VK_F8)) SpawnRat(48);
    if (Pressed(VK_F9)) CastAt(s_beam, 195, "DivineBuster");
    if (Pressed(VK_F10)) CastAt(s_missile, 194, "DivineShooter");
    if (Pressed(VK_F11)) { s_testIdx = (s_testIdx + 1) % (int)(sizeof kTest / sizeof *kTest); CastTest(); }
    if (Pressed(VK_F4) && s_testIdx >= 0) CastTest();
    if (Pressed(VK_F7)) {   // cycle: none -> Witch -> Half-Witch -> none
        g_dbgForceClass = g_dbgForceClass == 0 ? 110 : g_dbgForceClass == 110 ? 111 : 0;
        Log("DEBUG: force class %d, player Health %.2f", g_dbgForceClass, HealthOf(PlayerInst()));
    }
    if (Pressed(VK_F5)) DebugProbe();
    if (Pressed(VK_F6)) DebugFillExp();
    { extern void AutotestTick(void* self, bool inGame); AutotestTick(self, true); }
    if (s_watch > 0) {
        static double last = -2;
        double h = HealthOf(g_dbgTarget);
        if (h != last) { Log("DEBUG: test rat Health %.2f", h); last = h; }
        // a dead rat is destroyed shortly after: drop the pointer now, never read freed memory
        if (--s_watch == 0 || h <= 0) { g_dbgTarget = nullptr; last = -2; s_watch = 0; }
    }
}
void DebugInit() {
    if (!g_debugMode) return;   // debug.txt or autotest.txt
    s_solid = (GmlScript)FindScript("gml_Script_CheckIfSolid");
    { extern void AutotestInit(); AutotestInit(); }
    s_createRat = (GmlScript)FindScript("gml_Script_CreateRat");
    s_beam = (GmlScript)FindScript("gml_Script_Incantation_EnergyBeam");
    s_missile = (GmlScript)FindScript("gml_Script_Incantation_EnergyMissile");
    void* t = FindScript("gml_Object_TimeControl_Step_0");
    if (!t || MH_CreateHook(t, (void*)h_TCStep, (void**)&o_TCStep) != MH_OK || MH_EnableHook(t) != MH_OK) {
        Log("DEBUG: hotkey hook failed"); return;
    }
    Log("DEBUG: hotkeys on (F6 exp, F8 rat, F9 buster test, F10 shooter test)");
}
