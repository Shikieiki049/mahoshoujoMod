// DredMod: the DLL-implemented magical-girl spells (abilities whose incantation is Incantation_Blank).
// MgSpellCast() is called from the Blank hook with the caster, target, rank and power of the cast. Every spell
// pays its energy through the game's own ExpendEnergy (so corruption, ENG scaling and the HUD stay right),
// then acts through world.cpp (DealDamage / DealHeal, enemies in range) and status.cpp (our own statuses).
// Delayed parts (arrow rain, pistol bursts, bombs, towers, cages, Starlight Breaker charge) go through a small
// job queue advanced from the player's Step, so they freeze with the game and never outlive a floor change
// (a job whose caster is gone is dropped).
#include "gml.h"
#include "status.h"
#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <functional>
#include <vector>

RValue* InstVar(void* inst, int slot);
int InstId(void* inst);
void* PlayerInst();
void* WorldInst(int id);
float PosX(void* inst); float PosY(void* inst);
bool IsEnemy(void* inst); bool Alive(void* inst);
int EnemiesNear(float x, float y, float r, void** out, int max);
int AlliesNear(float x, float y, float r, void** out, int max);
void* NearestEnemy(float x, float y, float r);
void DealDamage(void* attacker, void* target, double amount, int type);
void DealHeal(void* healer, void* target, double amount);
double WorldReal(void* inst, int slot, double def);
void MagicAddCorruptionPct(double pct);
void MagicAddEnergyPct(void* p, double pct);
int MagicForm();
void FxCast(int ab, int form, int rank);
void FxWorld(int kind, float x, float y, float scale, int dur, int col);
bool FxPut(int spr, float x, float y, int dur, float scale, float rot, int col, float alpha, int delay, bool solid, bool top);
void FxPutEx(float grow0, int growFrames, float xm, float ym, float vx, float vy, float grav, float spin, bool flick);
void FxBeam(float x0, float y0, float x1, float y1, float width, int dur, int col, int delay);
void FxRing(float x, float y, float r0, float r1, int dur, int col, int delay);
void FxGlow(float x, float y, float radius, int dur, int col, int delay);
void FxSparks(float x, float y, int n, float speed, int dur, int col, int delay, float grav);
void FxPart(int kind, float x, float y, float vx, float vy, int dur, float scale, int col, int delay, float grav);
void FxCircleAt(int fam, float x, float y, float scale, int dur, int col, bool top, int delay);
int FxSpr(const char* name); int FxFamilyOf(const char* n);
bool AimPoint(void* p, float* x, float* y);
bool AdvExceed(); bool AdvSonic(); bool AdvOktavia(); bool AdvEnvoySayaka(); bool AdvBlaster(); int AdvFilmRank(); int AdvThunderExtra(); void AdvOnSpellCast(void* p);
bool WpnHasCutlass();
enum { V_HEALTH = 861, V_HEALTHMAX = 862, V_INT = 944 };
enum { PK_STAR, PK_PETAL, PK_FEATHER, PK_BOLT, PK_SHARD };
// colours (0xBBGGRR)
enum : int { C_PINK = 0xC878FF, C_NANOHA = 0xB464FF, C_GOLD = 0x46D7FF, C_HOMURA = 0xE66EA0, C_BRASS = 0x60D8FF, C_RED = 0x3C3CFF, C_WHITE = 0xFFFFFF, C_MADOKA = 0xC08CFF,
             C_AQUA = 0xFFE664, C_SEA = 0xDC8C28, C_NAVY = 0x6E2814, C_CRIMSON = 0x4628C8, C_WHITEGOLD = 0xC8F0FF };
static float Deg(float dx, float dy) { return -atan2f(dy, dx) * 57.29578f; }
enum { FXW_BOLT, FXW_PETALRAIN, FXW_STARBURST, FXW_SHARDS, FXW_PILLAR, FXW_CAGE, FXW_FLASH, FXW_DARKBURST };
static const float TILE = 16.f;

// ---- job queue ----
struct Job { int at; int caster; std::function<void(void*)> fn; };
static std::vector<Job> s_jobs;
static int s_now;
extern int g_curCastAb;
// a delayed part of a spell keeps the spell's id (hits it deals are tagged with it: multipliers, autotest)
static void Later(int frames, void* caster, std::function<void(void*)> fn) {
    int ab = g_curCastAb;
    s_jobs.push_back({s_now + frames, InstId(caster), [fn, ab](void* c) { int o = g_curCastAb; g_curCastAb = ab; fn(c); g_curCastAb = o; }});
}

// ---- player health history for Rewind (3 s) ----
static double s_hpHist[180]; static int s_hpPos, s_hpFill;
static float s_pxHist[180], s_pyHist[180];   // and where the player stood

void MgSpellsTick() {
    s_now++;
    void* p = PlayerInst();
    if (p) { s_hpHist[s_hpPos] = WorldReal(p, V_HEALTH, 0); s_pxHist[s_hpPos] = PosX(p); s_pyHist[s_hpPos] = PosY(p); s_hpPos = (s_hpPos + 1) % 180; if (s_hpFill < 180) s_hpFill++; }
    for (size_t i = 0; i < s_jobs.size();) {
        if (s_jobs[i].at > s_now) { i++; continue; }
        Job j = s_jobs[i]; s_jobs.erase(s_jobs.begin() + i);
        void* c = WorldInst(j.caster);
        if (c && Alive(c)) j.fn(c);
    }
}
void MgSpellsReset() { s_jobs.clear(); s_hpFill = 0; }

// ---- helpers ----
static double Power(void* caster, double powerArg) {   // pays the energy like a vanilla incantation; returns the spell power
    static GmlScript expend = (GmlScript)FindScript("gml_Script_ExpendEnergy");
    if (!expend) return powerArg > 0 ? powerArg : WorldReal(caster, V_INT, 5);
    RValue a[3] = {}, r = {};
    a[0].real = InstId(caster); a[1].real = powerArg > 0 ? powerArg : WorldReal(caster, V_INT, 5); a[2].real = 3;
    for (auto& v : a) v.kind = VALUE_REAL;
    RValue* args[3] = {&a[0], &a[1], &a[2]};
    expend(caster, caster, &r, 3, args);
    double pw = (r.kind & 0xFFFFFF) == VALUE_REAL ? r.real : a[1].real;
    return pw > 0 ? pw : a[1].real;
}
// ---- walls: only the big spells go through them (design v2). Everything else needs a line of sight ----
bool LosClear(float x0, float y0, float x1, float y1); float LosDist(float x0, float y0, float x1, float y1);
bool LosTo(float x, float y, void* inst); void* NearestVisibleEnemy(float x, float y, float r);
bool MgPierces(int ab) {
    switch (ab) {
    case 196:   // Starlight Breaker
    case 336:   // Excellion Buster
    case 321: case 322:   // Law of Cycles, Arrow of Salvation
    case 309:   // Time Stop
    case 364: case 370: case 379:   // Arrow Through Space, Ascension, Zamber Breaker
    case 383: case 394: case 397:   // Wheel of Fate, Finale: Rhapsody Maelstrom, Sword Saint Symphony
        return true;
    }
    return false;
}
static bool Pierce() { return MgPierces(g_curCastAb); }
// enemies near (x, y) that the blast reaches (in sight of its centre unless the spell pierces walls)
static int EnemiesReached(float x, float y, float r, void** out, int max) {
    void* e[64]; int n = EnemiesNear(x, y, r, e, 64), k = 0; bool pr = Pierce();
    for (int i = 0; i < n && k < max; i++) if (pr || LosTo(x, y, e[i])) out[k++] = e[i];
    return k;
}
// a wall stopped something at (x, y): a small burst of the spell's colour against it
static void WallSpark(float x, float y, int col) { FxSparks(x, y, 6, 1.6f, 14, col, 0, 0.06f); FxGlow(x, y, 7, 8, col, 0); }
static void HitArea(void* caster, float x, float y, float r, double dmg, int st = -1, int stFrames = 0, double stPower = 0) {
    void* e[32]; int n = EnemiesReached(x, y - 6, r, e, 32);
    for (int i = 0; i < n; i++) {
        DealDamage(caster, e[i], dmg, 0);
        if (st >= 0) StatusApply(st, e[i], caster, stFrames, stPower);
    }
}
// Every targeted spell acts on the nearest enemy Character to the caster within kTargetRange (never a crate or
// a barrel, never the clicked spot): with nobody in range it centres on the caster.
static const float kTargetRange = 12 * TILE;
static void* EnemyTarget(void* caster, void*) {
    { extern int g_aimRat; extern void* g_dbgTarget; if (g_aimRat && g_dbgTarget && caster == PlayerInst() && Alive(g_dbgTarget)) return g_dbgTarget; }   // autotest: the test rat
    return Pierce() ? NearestEnemy(PosX(caster), PosY(caster), kTargetRange) : NearestVisibleEnemy(PosX(caster), PosY(caster), kTargetRange);
}
static void TargetPos(void* caster, void* target, float* x, float* y) {
    void* t = EnemyTarget(caster, target);
    if (t) { *x = PosX(t); *y = PosY(t); } else { *x = PosX(caster); *y = PosY(caster); }
}
static float Rnd(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }
static float SegDist(float px, float py, float ax, float ay, float bx, float by, float* tOut = nullptr) {
    float dx = bx - ax, dy = by - ay, L = dx * dx + dy * dy; if (L < 1e-3f) L = 1e-3f;
    float t = ((px - ax) * dx + (py - ay) * dy) / L; t = t < 0 ? 0 : t > 1 ? 1 : t;
    if (tOut) *tOut = t;
    float qx = ax + t * dx - px, qy = ay + t * dy - py; return sqrtf(qx * qx + qy * qy);
}
// enemies within hw of the segment (characters are about 12 px tall: their centre is a little above their feet)
static int EnemiesOnLine(float x0, float y0, float x1, float y1, float hw, void** out, int max) {
    float mx = (x0 + x1) / 2, my = (y0 + y1) / 2, r = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0)) / 2 + hw + 8;
    void* e[64]; int n = EnemiesNear(mx, my, r, e, 64), k = 0;
    for (int i = 0; i < n && k < max; i++) if (SegDist(PosX(e[i]), PosY(e[i]) - 6, x0, y0, x1, y1) <= hw + 6) out[k++] = e[i];
    return k;
}
// a line spell is cut where it meets a wall (unless it pierces): returns the end point it reaches
static void CutLine(float x0, float y0, float* x1, float* y1) {
    if (Pierce()) return;
    float L = sqrtf((*x1 - x0) * (*x1 - x0) + (*y1 - y0) * (*y1 - y0)); if (L < 1) return;
    float d = LosDist(x0, y0, *x1, *y1);
    if (d < L) { *x1 = x0 + (*x1 - x0) * d / L; *y1 = y0 + (*y1 - y0) * d / L; }
}
static int HitLine(void* c, float x0, float y0, float x1, float y1, float hw, double dmg, int st = -1, int stFrames = 0) {
    CutLine(x0, y0, &x1, &y1);
    void* e[32]; int n = EnemiesOnLine(x0, y0, x1, y1, hw, e, 32);
    for (int i = 0; i < n; i++) { DealDamage(c, e[i], dmg, 0); if (st >= 0) StatusApply(st, e[i], c, stFrames, 0); }
    return n;
}
// direction the caster aims: the player aims with the mouse, anyone else at the nearest enemy
static void AimDir(void* c, float* dx, float* dy) {
    float ax, ay, cx = PosX(c), cy = PosY(c) - 6;
    bool ok = c == PlayerInst() && AimPoint(c, &ax, &ay);
    { extern int g_aimRat; extern void* g_dbgTarget; if (g_aimRat && g_dbgTarget && c == PlayerInst() && Alive(g_dbgTarget)) { ax = PosX(g_dbgTarget); ay = PosY(g_dbgTarget) - 6; ok = true; } }   // autotest
    if (!ok) { void* t = EnemyTarget(c, nullptr); if (t) { ax = PosX(t); ay = PosY(t) - 6; ok = true; } }
    float x = ok ? ax - cx : 1, y = ok ? ay - cy : 0, L = sqrtf(x * x + y * y);
    if (L < 1) { x = 1; y = 0; L = 1; }
    *dx = x / L; *dy = y / L;
}
// one gun shot from the caster along the aim (+ spread degrees): muzzle flash, tracer, casing, first enemy hit
static void GunShot(void* c, float spreadDeg, double dmg, bool smg) {
    static int muzzle = FxSpr("mgfx_muzzle"), casing = FxSpr("mgfx_casing");
    float dx, dy; AimDir(c, &dx, &dy);
    float a = atan2f(dy, dx) + Rnd(-spreadDeg, spreadDeg) * 0.01745f; dx = cosf(a); dy = sinf(a);
    float cx = PosX(c), cy = PosY(c) - 6, mx = cx + dx * 8, my = cy + dy * 8, range = 15 * TILE;
    bool wall = false;
    { float ex = mx + dx * range, ey = my + dy * range; float d = LosDist(cx, cy, ex, ey); if (d < range + 8) { range = d - 8 > 0 ? d - 8 : 0; wall = true; } }
    void* e[32]; int n = EnemiesOnLine(mx, my, mx + dx * range, my + dy * range, smg ? 5 : 6, e, 32);
    void* hit = nullptr; float best = 2;
    for (int i = 0; i < n; i++) { float t; SegDist(PosX(e[i]), PosY(e[i]) - 6, mx, my, mx + dx * range, my + dy * range, &t); if (t < best) { best = t; hit = e[i]; } }
    float ex = hit ? PosX(hit) : mx + dx * range, ey = hit ? PosY(hit) - 6 : my + dy * range;
    if (muzzle >= 0 && FxPut(muzzle, mx, my, smg ? 3 : 5, smg ? 0.8f : 1.2f, Deg(dx, dy), C_BRASS, 1, 0, false, true)) FxPutEx(0.6f, 2, 1, 1, 0, 0, 0, 0, false);
    FxGlow(mx, my, smg ? 6 : 10, 5, C_BRASS, 0);
    FxBeam(mx, my, ex, ey, smg ? 1.2f : 2.0f, smg ? 4 : 6, C_BRASS, 0);
    SfxPlay(smg ? "smg" : "pistol", smg ? 0.45 : 0.75, 1, smg ? 0.08 : 0.04);
    if (!smg) SfxPlay("casing", 0.3, 1, 0.1);
    if (wall && !hit) SfxPlay("wall_fizz", 0.3, 1, 0.1);
    if (casing >= 0 && FxPut(casing, cx - dx * 2, cy - 2, 34, 1.2f, Rnd(0, 360), C_WHITE, 1, 0, true, true))
        FxPutEx(1, 0, 1, 1, -dx * Rnd(0.6f, 1.2f) + Rnd(-0.3f, 0.3f), -Rnd(1.4f, 2.0f), 0.14f, Rnd(-25, 25), false);
    FxSparks(ex, ey, hit ? (smg ? 4 : 7) : wall ? 4 : 2, hit || wall ? 1.8f : 1.0f, 12, hit || wall ? C_BRASS : C_WHITE, 0, 0.08f);
    if (hit) { DealDamage(c, hit, dmg, 0); if (!smg) FxRing(ex, ey, 2, 12, 10, C_HOMURA, 0); }
}

// ---- the spells ----
static bool CastCore(int ab, void* caster, void* target, int rank, double P, int form, bool replay);
bool MgSpellCast(int ab, void* caster, void* target, int rank, double powerArg) {
    if (!caster) return false;
    switch (ab) {
    case 303: case 308: case 309: case 310: case 311: case 314: case 317:
    case 321: case 323: case 324: case 326: case 327: case 329:
    case 316: case 319: case 325: case 328: case 330:
    case 196: case 322: case 331: case 336: case 339: break;
    case 346: case 349: case 352: case 355: case 364: case 367: case 370: case 373: case 376: case 379: break;   // second-row actives
    case 380: case 381: case 382: case 383: case 384: case 385: case 386: case 387: case 388: case 391: case 394: case 397: break;   // Sayaka / Oktavia / Envoy
    default: return false;   // the toggles are handled in magic.cpp / advanced.cpp
    }
    int form = caster == PlayerInst() ? MagicForm() : 0;
    double P = Power(caster, powerArg);
    FxCast(ab, form, rank);
    SfxCast(ab);
    if (caster == PlayerInst()) { AdvOnSpellCast(caster); extern void SpireRelicOnCast(void*, int); SpireRelicOnCast(caster, ab); }
    CastCore(ab, caster, target, rank, P, form, false);
    // Film of Memories (Homulilly): every 3rd (rank 2: 2nd) damaging spell is replayed a second later
    static const int replayable[] = {308, 310, 314, 317, 322, 326, 327, 329, 331, 336, 339, 196, 352, 355, 364, 367, 370, 373, 379, 380, 383, 385, 386, 387, 388, 391, 394, 397};
    bool rep = false; for (int r : replayable) if (r == ab) rep = true;
    if (rep && caster == PlayerInst() && AdvFilmRank() > 0) {
        static int count; int fr = AdvFilmRank();
        if (++count >= (fr >= 2 ? 2 : 3)) {
            count = 0; extern double WpnFilmMul(); double rp = P * (fr >= 2 ? 0.8 : 0.6) * WpnFilmMul();
            static int film = FxSpr("mgfx_film");
            float cx = PosX(caster), cy = PosY(caster);
            for (int k = 0; k < 6; k++) if (film >= 0 && FxPut(film, cx - 40 + k * 14.f, cy - 34, 70, 1, 0, C_WHITE, 0.9f, k * 3, true, true)) FxPutEx(0.2f, 6, 1, 1, 0.5f, 0, 0, 0, false);
            Later(60, caster, [ab, rank, rp, form](void* c) {
                FxCircleAt(FxFamilyOf("homura"), PosX(c), PosY(c), 0.9f, 40, 0xD2C8DC, false, 0);
                DLog("SPELL: Film of Memories replays %d at %.2f", ab, rp);
                CastCore(ab, c, nullptr, rank, rp, form, true);
            });
        }
    }
    DLog("SPELL: custom %d rank %d power %.2f form %d", ab, rank, P, form);
    return true;
}

static bool CastCore(int ab, void* caster, void* target, int rank, double P, int form, bool replay) {
    float cx = PosX(caster), cy = PosY(caster);
    struct CastTag { int o; CastTag(int a) : o(g_curCastAb) { g_curCastAb = a; } ~CastTag() { g_curCastAb = o; } } tag(ab);
    switch (ab) {
    case 316: case 319: case 325: case 328: case 330: {   // familiars
        extern int FamiliarSummon(int ability, int count, int cap, bool strong);
        int count = ab == 316 || ab == 319 ? 1 : ab == 325 ? (rank >= 2 ? 3 : 2) : 3;
        int cap = ab == 316 ? 3 : ab == 319 ? 1 : 3;
        if (replay) break;
        int made = FamiliarSummon(ab, count, cap, rank >= 2 || ab >= 325);
        DLog("SPELL: %d summoned %d familiar(s)", ab, made);
        break;
    }
    case 303:   // Transformation
        StatusApply(ST_TRANSFORM, caster, caster, (rank >= 2 ? 30 : 20) * 60, 0.02);
        if (rank >= 2) StatusCleanse(caster);
        break;
    case 308: {   // Rain of Flowers: 12 arrows around the target over ~1 s
        float tx, ty; TargetPos(caster, target, &tx, &ty);
        for (int k = 0; k < 12; k++) {
            float ax = tx + Rnd(-2.5f, 2.5f) * TILE, ay = ty + Rnd(-2.5f, 2.5f) * TILE;
            Later(10 + k * 5, caster, [ax, ay, P](void* c) { SfxPlay("petal_hit", 0.35, 1, 0.12); FxWorld(FXW_PETALRAIN, ax, ay, 0.6f, 24, 0xC08CFF); HitArea(c, ax, ay, 1.2f * TILE, 0.5 * P); });
        }
        break;
    }
    case 309: {   // Time Stop
        int fr = (rank >= 2 ? 6 : 4) * 60;
        void* e[48]; int n = EnemiesNear(cx, cy, 10 * TILE, e, 48);
        for (int i = 0; i < n; i++) StatusApply(ST_TIMESTOP, e[i], caster, fr, 0);
        FxWorld(FXW_FLASH, cx, cy, 2.0f, 30, 0xF0C8E6);
        break;
    }
    case 310: {   // Arsenal: pistol (3 shots toward the cursor), rank 2: then an SMG spray
        for (int k = 0; k < 3; k++) Later(k * 9, caster, [P](void* c) { GunShot(c, 2, 0.6 * P, false); });
        if (rank >= 2) {
            Later(30, caster, [](void* c) { FxCircleAt(FxFamilyOf("homura"), PosX(c), PosY(c), 0.6f, 20, C_WHITE, true, 0); FxGlow(PosX(c), PosY(c) - 6, 14, 10, C_HOMURA, 0); });
            for (int k = 0; k < 14; k++) Later(36 + k * 3, caster, [P](void* c) { GunShot(c, 7, 0.22 * P, true); });
        }
        break;
    }
    case 311: {   // Rewind: back to where you stood 2 s ago, health of 3 s ago (never lower) + 20% max health,
                  // debuffs dropped; enemies around the spot you leave are frozen in time for 1.5 s
        double now = WorldReal(caster, V_HEALTH, 0), old = s_hpFill >= 180 ? s_hpHist[s_hpPos] : s_hpHist[0];
        double mx = WorldReal(caster, V_HEALTHMAX, now);
        float x0 = PosX(caster), y0 = PosY(caster);
        void* e[32]; int n = EnemiesNear(x0, y0, 2.5f * TILE, e, 32);
        for (int i = 0; i < n; i++) StatusApply(ST_TIMESTOP, e[i], caster, 90, 0);
        FxCircleAt(FxFamilyOf("homura"), x0, y0, 1.2f, 40, C_WHITE, true, 0); FxRing(x0, y0, 4, 2.5f * TILE, 24, C_HOMURA, 0);
        if (s_hpFill >= 120) {   // the spot of 2 s ago (120 frames back)
            int k = (s_hpPos - 120 + 180) % 180; float nx = s_pxHist[k], ny = s_pyHist[k];
            if (fabsf(nx - x0) < 20 * TILE && fabsf(ny - y0) < 20 * TILE) { *(float*)((char*)caster + 0xB4) = nx; *(float*)((char*)caster + 0xB8) = ny; }
        }
        RValue* hp = InstVar(caster, V_HEALTH);
        if (hp && (hp->kind & 0xFFFFFF) == VALUE_REAL) { double v = (old > now ? old : now) + 0.2 * mx; hp->real = v > mx ? mx : v; }
        StatusCleanse(caster);
        float x1 = PosX(caster), y1 = PosY(caster);
        FxGlow(x1, y1 - 6, 18, 24, C_HOMURA, 0); FxRing(x1, y1, 30, 4, 20, C_WHITE, 0);
        for (int k = 0; k < 10; k++) { float a = k * 0.6283f; FxPart(PK_SHARD, x1 + cosf(a) * 24, y1 + sinf(a) * 16, -cosf(a) * 1.2f, -sinf(a) * 0.8f, 20, 1, C_HOMURA, 0, 0); }
        DLog("SPELL: rewind %.1f -> %.1f, %.0f,%.0f -> %.0f,%.0f, %d frozen", now, hp ? hp->real : -1, x0, y0, x1, y1, n);
        break;
    }
    case 314: {   // Thunder Rage: strikes around the nearest enemy (+3 with Sonic Form)
        float tx, ty; TargetPos(caster, target, &tx, &ty);
        int n = 6 + AdvThunderExtra();
        for (int k = 0; k < n; k++) {
            float ax = tx + Rnd(-2, 2) * TILE, ay = ty + Rnd(-2, 2) * TILE;
            if (k == 0) { ax = tx; ay = ty; }
            Later(6 + k * 7, caster, [ax, ay, P](void* c) {
                SfxPlay("thunder", 0.6, 1, 0.1);
                float jx = ax + Rnd(-10, 10);
                FxBeam(jx, ay - 90, ax + Rnd(-4, 4), ay - 40, 3, 8, C_GOLD, 0); FxBeam(ax + Rnd(-4, 4), ay - 40, ax, ay, 3.5f, 8, C_GOLD, 0);
                FxWorld(FXW_BOLT, ax, ay, 0.8f, 14, C_GOLD); FxRing(ax, ay, 2, 22, 12, C_GOLD, 0);
                HitArea(c, ax, ay, 1.5f * TILE, 0.6 * P, ST_PARALYZE, 90, 0); });
        }
        break;
    }
    case 317: {   // Grief Orb: hit + curse
        void* t = EnemyTarget(caster, target);
        if (!t) break;
        DealDamage(caster, t, 0.6 * P, 0);
        StatusApply(ST_CURSE, t, caster, (rank >= 2 ? 10 : 6) * 60, 0.3 * P);
        FxWorld(FXW_DARKBURST, PosX(t), PosY(t), 0.6f, 24, 0xAA3C8C);
        break;
    }
    case 321: {   // Law of Cycles
        DealHeal(caster, caster, WorldReal(caster, V_HEALTHMAX, 0));
        MagicAddCorruptionPct(-100);
        { extern void OnSpellCast(int); OnSpellCast(321); }   // grief purified for a while
        StatusCleanse(caster);
        HitArea(caster, cx, cy, 10 * TILE, 2.0 * P);
        FxWorld(FXW_FLASH, cx, cy, 3.0f, 50, 0xD0F0FF);
        break;
    }
    case 323: {   // Angel Wings
        int fr = (rank >= 2 ? 25 : 15) * 60;
        StatusApply(ST_ANGELWINGS, caster, caster, fr, 0);
        void* a[16]; int n = AlliesNear(cx, cy, 6 * TILE, a, 16);
        for (int i = 0; i < n; i++) StatusApply(ST_BLESS, a[i], caster, fr, 0.03);
        break;
    }
    case 324:   // Devil Wings
        StatusApply(ST_DEVILWINGS, caster, caster, (rank >= 2 ? 25 : 15) * 60, 0.15 * P);
        break;
    case 326: {   // Order of Love
        float tx, ty; TargetPos(caster, target, &tx, &ty);
        HitArea(caster, tx, ty, 4 * TILE, 1.2 * P, ST_BIND, 240, 0);
        FxWorld(FXW_CAGE, tx, ty, 1.0f, 60, 0x3C1E8C);
        break;
    }
    case 327: {   // Salvation: drain every enemy nearby
        float r = (rank >= 2 ? 10 : 7.5f) * TILE; double d = (rank >= 2 ? 1.04 : 0.8) * P;
        void* e[32]; int n = EnemiesReached(cx, cy - 6, r, e, 32);
        for (int i = 0; i < n; i++) { DealDamage(caster, e[i], d, 0); FxWorld(FXW_SHARDS, PosX(e[i]), PosY(e[i]), 0.5f, 20, 0xBEB4D2); }
        if (n) DealHeal(caster, caster, d * n);
        break;
    }
    case 196: {   // Starlight Breaker: 2 s gathering the magic around, then a huge beam toward the cursor
        bool ex = AdvExceed();
        int hits = ex ? 16 : 12; float width = (ex ? 1.3f : 1.f) * 52, len = 24 * TILE;
        extern int KitStarlightCharge(int);
        int charge = replay ? 30 : KitStarlightCharge(120);   // Magic Gathering
        if (!replay) StatusApply(ST_CHARGE, caster, caster, charge, 0);
        FxCircleAt(FxFamilyOf("nanoha"), cx, cy, 2.4f, charge + 40, C_WHITE, false, 0);
        for (int k = 0; k < charge / 4; k++) Later(k * 4, caster, [k, charge](void* c) {   // stars streaming in from everywhere
            float x = PosX(c), y = PosY(c) - 8;
            for (int i = 0; i < 4; i++) { float a = Rnd(0, 6.2832f), r = Rnd(110, 190); float sx = x + cosf(a) * r, sy = y + sinf(a) * r * 0.7f;
                FxPart(PK_STAR, sx, sy, (x - sx) / 24, (y - sy) / 24, 24, Rnd(0.8f, 1.5f), i & 1 ? C_PINK : C_WHITE, 0, 0); }
            FxGlow(x, y, 6 + 22.f * k / (charge / 4), 8, C_PINK, 0);
            if (k % 8 == 0) FxRing(x, y, 60, 6, 20, C_NANOHA, 0);
        });
        Later(charge, caster, [P, hits, width, len](void* c) {
            float dx, dy; AimDir(c, &dx, &dy);
            SfxPlay("starlight_fire", 1.0);
            float x0 = PosX(c) + dx * 12, y0 = PosY(c) - 8 + dy * 12, x1 = x0 + dx * len, y1 = y0 + dy * len;
            int dur = hits * 6 + 18;
            FxBeam(x0, y0, x1, y1, width * 1.5f, dur, C_NANOHA, 0);
            FxBeam(x0, y0, x1, y1, width, dur, C_PINK, 0);
            FxCircleAt(FxFamilyOf("nanoha"), x0, y0, 1.4f, dur, C_WHITE, true, 0);
            static int ring = FxSpr("mgfx_shockring");
            for (int k = 0; k < dur / 5; k++) if (ring >= 0 && FxPut(ring, x0, y0, 22, width / 28, Deg(dx, dy), C_WHITE, 0.8f, k * 5, false, true))
                FxPutEx(0.5f, 6, 0.3f, 1, dx * len / 22, dy * len / 22, 0, 0, false);   // rings racing down the beam
            for (int h = 0; h < hits; h++) Later(h * 6, c, [x0, y0, x1, y1, width, P, h](void* cc) {
                HitLine(cc, x0, y0, x1, y1, width / 2, 0.45 * P);
                float t = Rnd(0.1f, 1); FxSparks(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, 4, 2.4f, 16, C_PINK, 0, 0);
            });
            Later(hits * 6, c, [x1, y1, width](void*) { FxRing(x1, y1, 10, width * 1.6f, 30, C_PINK, 0); FxRing(x1, y1, 6, width, 24, C_WHITE, 4); FxSparks(x1, y1, 24, 3.2f, 30, C_PINK, 0, 0.03f); });
        });
        break;
    }
    case 322: {   // Arrow of Salvation: an arrow to the heavens, a giant arrow falls on the nearest enemy, a pillar of light
        static int arrow = FxSpr("mgfx_arrow");
        float tx, ty; TargetPos(caster, target, &tx, &ty);
        int nh = rank >= 2 ? 12 : 8;
        if (arrow >= 0 && FxPut(arrow, cx, cy - 10, 16, 1.0f, 90, C_MADOKA, 1, 0, false, true)) FxPutEx(1, 0, 1, 1, 0, -10, 0, 0, false);
        FxGlow(cx, cy - 10, 16, 14, C_MADOKA, 0);
        FxCircleAt(FxFamilyOf("madoka"), tx, ty - 120, 1.8f, 70, C_WHITE, true, 14);
        FxGlow(tx, ty - 120, 30, 50, C_MADOKA, 14);
        if (arrow >= 0 && FxPut(arrow, tx, ty - 120, 12, 2.8f, -90, 0xDCC8FF, 1, 30, false, true)) FxPutEx(1, 0, 1, 1, 0, 10, 0, 0, false);
        for (int k = 0; k < 12; k++) FxPart(PK_PETAL, tx + Rnd(-8, 8), ty - 120 + k * 10.f, Rnd(-0.6f, 0.6f), 0.4f, 34, 1.2f, C_WHITE, 30 + k, 0.02f);
        Later(42, caster, [tx, ty, P, nh](void* c) {
            FxRing(tx, ty, 4, 80, 32, C_MADOKA, 0); FxRing(tx, ty, 4, 50, 24, C_WHITE, 4);
            FxBeam(tx, ty - 170, tx, ty + 2, 30, nh * 5 + 20, C_MADOKA, 0);
            FxCircleAt(FxFamilyOf("madoka"), tx, ty, 2.0f, nh * 5 + 30, C_WHITE, false, 0);
            for (int k = 0; k < 24; k++) { float a = Rnd(0, 6.2832f), v = Rnd(1, 3); FxPart(k & 1 ? PK_PETAL : PK_FEATHER, tx, ty - 6, cosf(a) * v, sinf(a) * v * 0.6f - 1, 40, 1.3f, C_WHITE, 0, 0.03f); }
            for (int h = 0; h < nh; h++) Later(h * 5, c, [tx, ty, P](void* cc) { HitArea(cc, tx, ty, 2.5f * TILE, 0.5 * P); });
            Later(8, c, [tx, ty, P](void* cc) {   // six arrows scatter to the enemies around
                void* e[6]; int n = EnemiesNear(tx, ty, 8 * TILE, e, 6);
                for (int i = 0; i < n; i++) {
                    float ex = PosX(e[i]), ey = PosY(e[i]) - 6, dx = ex - tx, dy = ey - (ty - 20);
                    if (arrow >= 0 && FxPut(arrow, tx, ty - 20, 8, 0.8f, Deg(dx, dy), C_MADOKA, 1, 0, false, true)) FxPutEx(1, 0, 1, 1, dx / 8, dy / 8, 0, 0, false);
                    int id = InstId(e[i]);
                    Later(8, cc, [id, P](void* c3) { void* t = WorldInst(id); if (t && Alive(t)) { DealDamage(c3, t, 0.5 * P, 0); FxSparks(PosX(t), PosY(t) - 6, 6, 1.6f, 16, C_MADOKA, 0, 0.04f); } });
                }
            });
        });
        break;
    }
    case 329: {   // Tower of Grief: two black towers rise around the nearest enemy, a weeping witch of light between them
        static int tower = FxSpr("mgfx_tower"), grief = FxSpr("mgfx_grief");
        float tx, ty; TargetPos(caster, target, &tx, &ty);
        int secs = rank >= 2 ? 6 : 4, dur = secs * 60;
        float lx = tx - 30, rx = tx + 30, by = ty + 4;
        for (float x : {lx, rx}) {
            if (tower >= 0 && FxPut(tower, x, by, dur + 20, 1.1f, 0, C_WHITE, 1, 0, true, true)) FxPutEx(0.05f, 18, 1, 1, 0, 0, 0, 0, false);
            FxSparks(x, by, 10, 1.4f, 24, 0x5A4650, 0, 0.06f);
        }
        if (grief >= 0 && FxPut(grief, tx, ty - 10, dur, 1.5f, 0, C_RED, 0.9f, 16, false, true)) FxPutEx(0.2f, 24, 1, 1, 0, 0, 0, 0, true);
        FxGlow(tx, ty - 20, 34, dur, 0x2828B4, 10);
        for (int k = 0; k < dur / 6; k++) Later(16 + k * 6, caster, [lx, rx, by](void*) {   // red lightning between the towers and into her
            float tyy = by - 84, mx = (lx + rx) / 2 + Rnd(-6, 6), my = tyy + Rnd(-10, 6);
            FxBeam(lx, tyy, mx, my, 2.2f, 7, C_RED, 0); FxBeam(mx, my, rx, tyy, 2.2f, 7, C_RED, 0);
            if (rand() % 3 == 0) FxBeam(rand() & 1 ? lx : rx, by - Rnd(20, 70), (lx + rx) / 2, by - 24, 1.6f, 6, C_RED, 0);
        });
        for (int k = 1; k <= secs * 2; k++) Later(k * 30, caster, [tx, ty, P](void* c) {
            HitArea(c, tx, ty, 3 * TILE, 0.5 * P, ST_BIND, 40, 0); FxRing(tx, ty, 6, 3 * TILE, 22, C_RED, 0); });
        Later(dur, caster, [lx, rx, by](void*) { for (float x : {lx, rx}) for (int i = 0; i < 10; i++) FxPart(PK_SHARD, x + Rnd(-6, 6), by - Rnd(0, 70), Rnd(-1, 1), Rnd(-1, 0), 30, 1.2f, 0x502832, 0, 0.12f); });
        break;
    }
    case 331: {   // Guillotine Rail: rails of iron slam through the nearest enemy from random angles
        static int rail = FxSpr("mgfx_rail");
        float tx, ty; TargetPos(caster, target, &tx, &ty);
        extern int WpnRailExtra(); int n = (rank >= 2 ? 7 : 5) + WpnRailExtra();
        for (int i = 0; i < n; i++) {
            float a = Rnd(0, 3.1416f), half = Rnd(5, 7) * TILE, ox = tx + Rnd(-8, 8), oy = ty - 4 + Rnd(-8, 8);
            float dx = cosf(a), dy = sinf(a);
            bool flip = rand() & 1; if (flip) { dx = -dx; dy = -dy; }
            float ax = ox - dx * half, ay = oy - dy * half, bx = ox + dx * half, by = oy + dy * half;
            int d0 = i * 8, tiles = (int)(2 * half / 14) + 1;
            for (int k = 0; k < tiles; k++) {
                float t = k / (float)(tiles - 1);
                if (rail >= 0 && FxPut(rail, ax + (bx - ax) * t, ay + (by - ay) * t, 100 - k / 2, 1, Deg(dx, dy), C_WHITE, 1, d0 + k / 2, true, true)) FxPutEx(1.6f, 3, 1, 1, 0, 0, 0, 0, false);
                if (k % 3 == 0) FxSparks(ax + (bx - ax) * t, ay + (by - ay) * t, 1, 1.2f, 10, C_BRASS, d0 + k / 2, 0.1f);
            }
            int land = d0 + tiles / 2;
            Later(land - 10 > 0 ? land - 10 : 0, caster, [](void*) { SfxPlay("rail", 0.6, 1, 0.08); });
            FxBeam(ax, ay, bx, by, 5, 7, C_WHITE, land);   // the blade's glint as it lands
            FxSparks(bx, by, 8, 2.4f, 16, C_BRASS, land, 0.1f);
            Later(land, caster, [ax, ay, bx, by, ox, oy, P](void* c) {   // the rails come out of nowhere: they reach what the target spot can see
                void* e[32]; int n = EnemiesOnLine(ax, ay, bx, by, 8, e, 32);
                for (int i = 0; i < n; i++) if (LosTo(ox, oy, e[i])) { extern int KitRailExtra(); DealDamage(c, e[i], 0.35 * P, 0); StatusApply(ST_TIMESTOP, e[i], c, 60 + KitRailExtra(), 0); } });
        }
        break;
    }
    case 336: {   // Excellion Buster A.C.S.: four spheres pin the enemy, a buster from you, then it all explodes
        void* t = EnemyTarget(caster, target);
        float dx, dy; AimDir(caster, &dx, &dy);
        float tx = t ? PosX(t) : cx + dx * 8 * TILE, ty = t ? PosY(t) - 6 : cy - 6 + dy * 8 * TILE;
        float x0 = cx + dx * 10, y0 = cy - 8 + dy * 10;
        if (t) { float L = sqrtf((tx - x0) * (tx - x0) + (ty - y0) * (ty - y0)); if (L > 1) { dx = (tx - x0) / L; dy = (ty - y0) / L; } }
        float x1 = tx + dx * 4 * TILE, y1 = ty + dy * 4 * TILE;
        double mul = AdvBlaster() ? 1.25 : 1;
        for (int k = 0; k < 4; k++) {
            float a = 0.785f + k * 1.5708f, sx = tx + cosf(a) * 40, sy = ty + sinf(a) * 28;
            FxPart(PK_STAR, cx, cy - 8, (sx - cx) / 14, (sy - cy + 8) / 14, 14, 1.4f, C_PINK, k * 3, 0);
            FxGlow(sx, sy, 9, 60, C_PINK, 14 + k * 3); FxCircleAt(FxFamilyOf("nanoha"), sx, sy, 0.35f, 60, C_WHITE, true, 14 + k * 3);
            FxBeam(sx, sy, tx, ty, 3.5f, 40, C_PINK, 26);
            for (int h = 0; h < 4; h++) Later(26 + h * 10, caster, [sx, sy, tx, ty, P, mul](void* c) { HitLine(c, sx, sy, tx, ty, 6, 0.2 * P * mul); });
        }
        FxBeam(x0, y0, x1, y1, 30, 44, C_NANOHA, 24); FxBeam(x0, y0, x1, y1, 20, 44, C_PINK, 24);
        FxCircleAt(FxFamilyOf("nanoha"), x0, y0, 0.9f, 60, C_WHITE, true, 10);
        for (int h = 0; h < 6; h++) Later(24 + h * 7, caster, [x0, y0, x1, y1, P, mul](void* c) { HitLine(c, x0, y0, x1, y1, 12, 0.4 * P * mul); });
        Later(70, caster, [tx, ty, P, mul](void* c) {
            FxRing(tx, ty, 6, 64, 30, C_PINK, 0); FxRing(tx, ty, 6, 40, 24, C_WHITE, 3); FxGlow(tx, ty, 40, 20, C_PINK, 0);
            FxSparks(tx, ty, 26, 3.4f, 30, C_PINK, 0, 0.03f); HitArea(c, tx, ty + 6, 3 * TILE, 1.5 * P * mul); });
        break;
    }
    case 339: {   // Riot Zamber: blink to the nearest enemy and cut it with twin blades of lightning
        static int slash = FxSpr("mgfx_slash");
        void* t = EnemyTarget(caster, target);
        float dx, dy; AimDir(caster, &dx, &dy);
        float tx = t ? PosX(t) : cx + dx * 5 * TILE, ty = t ? PosY(t) : cy + dy * 5 * TILE;
        if (!t) { float ex = tx, ey = ty; CutLine(cx, cy - 6, &ex, &ey); tx = ex; ty = ey + 6; }
        float nx = tx - (tx > cx ? 10.f : -10.f), ny = ty;
        FxBeam(cx, cy - 8, nx, ny - 8, 6, 10, C_GOLD, 0); FxBeam(cx, cy - 8, nx, ny - 8, 2, 10, C_WHITE, 0);
        for (int i = 0; i < 4; i++) FxPart(PK_BOLT, cx + (nx - cx) * i / 4, cy - 8 + (ny - cy) * i / 4, 0, 0, 10, 1.6f, C_GOLD, i, 0);
        if (t && caster == PlayerInst()) { *(float*)((char*)caster + 0xB4) = nx; *(float*)((char*)caster + 0xB8) = ny; }
        int id = t ? InstId(t) : -1;
        for (int k = 0; k < 6; k++) Later(4 + k * 5, caster, [id, k, P, tx, ty](void* c) {
            void* tt = id >= 0 ? WorldInst(id) : nullptr;
            float x = tt ? PosX(tt) : tx, y = (tt ? PosY(tt) : ty) - 6;
            SfxPlay("riot_slash", 0.65, 1, 0.12); if (k == 5) SfxPlay("thunder", 0.6, 1.2);
            float rot = Rnd(0, 360);
            if (slash >= 0 && FxPut(slash, x, y, 10, 1.5f, rot, C_GOLD, 1, 0, false, true)) FxPutEx(0.5f, 4, 1, 1, 0, 0, 0, 6, false);
            if (slash >= 0 && FxPut(slash, x, y, 8, 1.0f, rot + 180, C_WHITE, 1, 0, false, true)) FxPutEx(0.5f, 4, 1, 1, 0, 0, 0, -6, false);
            FxSparks(x, y, 4, 2.0f, 12, C_GOLD, 0, 0.05f);
            if (tt && Alive(tt)) DealDamage(c, tt, 0.45 * P, 0);
            HitArea(c, x, y + 6, 1.2f * TILE, 0.15 * P);
            if (k == 5) { if (tt) StatusApply(ST_PARALYZE, tt, c, 60, 0); FxBeam(x + 6, y - 80, x, y, 5, 10, C_GOLD, 0); FxRing(x, y, 4, 30, 16, C_GOLD, 0); }
        });
        break;
    }

    // ======== second-row actives (design v2) ========
    case 346: {   // Restrict Lock: pink rings of light lock the nearest enemy (and those around it)
        void* t = EnemyTarget(caster, target);
        float tx, ty; if (t) { tx = PosX(t); ty = PosY(t); } else { float dx, dy; AimDir(caster, &dx, &dy); tx = cx + dx * 4 * TILE; ty = cy + dy * 4 * TILE; }
        int fr = rank >= 2 ? 240 : 180;
        void* e[16]; int n = EnemiesReached(tx, ty - 6, 1.5f * TILE, e, 16);
        for (int i = 0; i < n; i++) { StatusApply(ST_BIND, e[i], caster, fr, 0); StatusApply(ST_RESTRICT, e[i], caster, fr, 0); DealDamage(caster, e[i], 0.3 * P, 0); }
        for (int k = 0; k < 3; k++) {   // three rings snapping shut, one after another, at three heights
            float ry = ty - 4 - k * 5.f;
            FxRing(tx, ry, 26, 9, 10, C_PINK, k * 5); FxRing(tx, ry, 26, 9, 10, C_WHITE, k * 5 + 1);
            for (int q = 0; q < 8; q++) { float a = q * 0.785f; FxPart(PK_STAR, tx + cosf(a) * 9, ry + sinf(a) * 3, 0, 0, fr / 2, 0.7f, q & 1 ? C_PINK : C_WHITE, k * 5 + 10, 0); }
        }
        FxCircleAt(FxFamilyOf("nanoha"), tx, ty, 0.6f, fr / 2, C_PINK, false, 0);
        FxBeam(cx, cy - 8, tx, ty - 8, 1.5f, 10, C_PINK, 0);
        Later(14, caster, [](void*) { SfxPlay("bind_lock", 0.8); });
        break;
    }
    case 349: {   // Guardian Barrier: a hexagon-patterned pink dome around you (allies inside take 35% less)
        extern void KitBarrierStart(float, float, int);
        int fr = (rank >= 2 ? 8 : 6) * 60;
        KitBarrierStart(cx, cy, fr);
        FxCircleAt(FxFamilyOf("madoka"), cx, cy, 2.2f, fr, C_MADOKA, false, 0);
        for (int k = 0; k < 6; k++) { float a = k * 1.047f; FxBeam(cx + cosf(a) * 52, cy - 20 + sinf(a) * 34, cx + cosf(a + 1.047f) * 52, cy - 20 + sinf(a + 1.047f) * 34, 2, 30, C_PINK, k * 2); }
        FxRing(cx, cy - 16, 8, 56, 24, C_PINK, 0); FxGlow(cx, cy - 16, 50, 30, C_MADOKA, 0);
        for (int t = 60; t < fr; t += 60) Later(t, caster, [cx, cy](void*) { FxRing(cx, cy - 16, 54, 56, 30, 0xE0B4FF, 0); for (int k = 0; k < 4; k++) FxPart(PK_PETAL, cx + Rnd(-50, 50), cy - Rnd(0, 50), 0, 0.2f, 40, 0.9f, C_PINK, k * 6, 0.01f); });
        Later(fr, caster, [cx, cy](void*) { for (int k = 0; k < 18; k++) FxPart(PK_PETAL, cx + Rnd(-50, 50), cy - Rnd(0, 50), Rnd(-0.5f, 0.5f), Rnd(-0.2f, 0.4f), 40, 1.0f, k & 1 ? C_PINK : C_WHITE, 0, 0.02f); });
        SfxPlay("barrier", 0.8);
        break;
    }
    case 352: {   // Shield Bomb: a pipe bomb from the shield; it rolls to the spot (a wall stops it), ticks and blows up
        int nb = rank >= 2 ? 3 : 1;
        float dx, dy; AimDir(caster, &dx, &dy);
        float reach = 5 * TILE;   // to the aimed spot (or the target), at most 5 tiles
        int stick = -1;   // the middle bomb sticks to the target it reaches (Homura plants them on the enemy)
        { float ax, ay; void* t = EnemyTarget(caster, target); if (t) stick = InstId(t);
          if (t) { ax = PosX(t); ay = PosY(t) - 6; } else if (!(caster == PlayerInst() && AimPoint(caster, &ax, &ay))) { ax = cx + dx * reach; ay = cy - 6 + dy * reach; }
          float L = sqrtf((ax - cx) * (ax - cx) + (ay - cy + 6) * (ay - cy + 6)); if (L > 4 && L < reach) reach = L;
          if (t && L > 4) { dx = (ax - cx) / L; dy = (ay - cy + 6) / L; } }
        for (int b = 0; b < nb; b++) {
            float ang = atan2f(dy, dx) + (b - (nb - 1) / 2.f) * 0.35f, ddx = cosf(ang), ddy = sinf(ang);
            float x0 = cx + ddx * 8, y0 = cy - 6, x1 = x0 + ddx * reach, y1 = y0 + ddy * reach;
            int sid = b == (nb - 1) / 2 ? stick : -1;
            { float L = reach, d = LosDist(x0, y0, x1, y1); if (d < L) { sid = -1; float k = (d - 6) / L; if (k < 0) k = 0; x1 = x0 + (x1 - x0) * k; y1 = y0 + (y1 - y0) * k; } }
            for (int k = 0; k < 12; k++) { float t = k / 11.f; FxPart(PK_SHARD, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t - sinf(t * 3.14f) * 18, 0, 0, 3, 0.9f, 0x5A5A64, k + b * 3, 0); }
            auto where = [sid](float& x, float& y) { void* tt = sid >= 0 ? WorldInst(sid) : nullptr; if (tt && Alive(tt)) { x = PosX(tt); y = PosY(tt) - 6; } };
            for (int k = 0; k < 6; k++) Later(14 + k * 8 + b * 3, caster, [x1, y1, k, where](void*) { float x = x1, y = y1; where(x, y); FxGlow(x, y, 3 + k * 0.4f, 4, k & 1 ? C_RED : C_WHITE, 0); if (k % 2 == 0) SfxPlay("bomb_tick", 0.35, 1 + k * 0.05); });
            Later(64 + b * 4, caster, [x1 = x1, y1 = y1, P, where](void* c) mutable { where(x1, y1);
                FxWorld(FXW_FLASH, x1, y1, 1.0f, 12, 0xC8F0FF);
                FxRing(x1, y1, 4, 3 * TILE, 18, 0x46A0FF, 0); FxGlow(x1, y1, 34, 14, 0x3C8CFF, 0); FxSparks(x1, y1, 26, 3.4f, 26, 0x46B4FF, 0, 0.08f);
                for (int k = 0; k < 8; k++) FxPart(PK_SHARD, x1, y1, Rnd(-2, 2), -Rnd(1, 3), 40, 1.2f, 0x323232, 0, 0.1f);
                SfxPlay("explosion", 0.8, 1, 0.08);
                HitArea(c, x1, y1 + 6, 2.5f * TILE, 1.5 * P);
            });
        }
        SfxPlay("bomb_throw", 0.7);
        break;
    }
    case 355: {   // Phalanx Shift: golden lances fill the sky behind you and rain on what you aim at
        void* t = EnemyTarget(caster, target);
        float tx, ty; if (t) { tx = PosX(t); ty = PosY(t); } else { float dx, dy; AimDir(caster, &dx, &dy); tx = cx + dx * 6 * TILE; ty = cy + dy * 6 * TILE; float ex = tx, ey = ty - 6; CutLine(cx, cy - 6, &ex, &ey); tx = ex; ty = ey + 6; }
        int n = rank >= 2 ? 38 : 30;
        FxCircleAt(FxFamilyOf("fate"), cx, cy - 40, 1.8f, 50 + n * 2, C_GOLD, true, 0);
        for (int i = 0; i < n; i++) {
            float ox = cx + Rnd(-56, 56), oy = cy - 30 - Rnd(0, 34), jx = Rnd(-1.4f, 1.4f) * TILE, jy = Rnd(-0.9f, 0.9f) * TILE;
            FxGlow(ox, oy, 4, 30 + i, C_GOLD, i / 2);   // the spheres appear one by one
            int tid = t ? InstId(t) : -1;
            Later(30 + i * 2, caster, [ox, oy, tx, ty, jx, jy, tid, i, P](void* c) {
                void* tt = tid >= 0 ? WorldInst(tid) : nullptr; bool live = tt && Alive(tt);
                float bx = live ? PosX(tt) : tx, by = live ? PosY(tt) : ty;   // the lances follow the target
                float k = i % 3 == 0 ? 0.25f : 1.f;   // every third lance aims true
                float ex = bx + jx * k, ey = by - 6 + jy * k;
                float px = PosX(c), py = PosY(c) - 6; CutLine(px, py, &ex, &ey);   // they reach what you can see (they come from the sky behind you)
                FxBeam(ox, oy, ex, ey, 2.4f, 5, C_GOLD, 0); FxBeam(ox, oy, ex, ey, 1, 5, C_WHITE, 0);
                FxSparks(ex, ey, 3, 1.6f, 10, C_GOLD, 0, 0.05f);
                SfxPlay("lancer", 0.3, 1.2, 0.15);
                void* e[8]; int m = EnemiesReached(ex, ey + 6, 0.9f * TILE, e, 8);
                for (int k = 0; k < m; k++) { DealDamage(c, e[k], 0.12 * P, 0); if (rand() % 4 == 0) StatusApply(ST_PARALYZE, e[k], c, 40, 0); }
            });
        }
        int tid0 = t ? InstId(t) : -1;
        if (rank >= 2) Later(30 + n * 2 + 10, caster, [tx0 = tx, ty0 = ty, tid0, P](void* c) {   // Spark End: the lances fuse into a giant one
            void* tt = tid0 >= 0 ? WorldInst(tid0) : nullptr; bool live = tt && Alive(tt);
            float tx = live ? PosX(tt) : tx0, ty = live ? PosY(tt) : ty0;
            float ox = tx, oy = ty - 120;
            FxBeam(ox, oy, tx, ty - 6, 10, 12, C_GOLD, 0); FxBeam(ox, oy, tx, ty - 6, 4, 12, C_WHITE, 0);
            FxRing(tx, ty, 6, 3 * TILE, 20, C_GOLD, 0); FxWorld(FXW_BOLT, tx, ty, 1.4f, 20, C_GOLD);
            SfxPlay("thunder", 0.8, 0.9);
            HitArea(c, tx, ty, 2.5f * TILE, 1.2 * P, ST_PARALYZE, 60);
        });
        SfxPlay("phalanx", 0.8);
        break;
    }
    case 364: {   // Arrow Through Space: a pink-gold arrow that tears the space it crosses (goes through walls)
        float dx, dy; AimDir(caster, &dx, &dy);
        float x0 = cx + dx * 10, y0 = cy - 8, x1 = x0 + dx * 26 * TILE, y1 = y0 + dy * 26 * TILE;
        double dmg = (rank >= 2 ? 4.0 : 3.0) * P;
        static int arrow = FxSpr("mgfx_arrow");
        if (arrow >= 0 && FxPut(arrow, x0, y0, 18, 1.6f, Deg(dx, dy), 0xB4E6FF, 1, 0, false, true)) FxPutEx(1, 0, 1, 1, dx * 24, dy * 24, 0, 0, false);
        FxBeam(x0, y0, x1, y1, 10, 30, C_MADOKA, 2); FxBeam(x0, y0, x1, y1, 3, 30, 0xC8F0FF, 2);
        for (int k = 0; k < 20; k++) { float t = k / 19.f; float px = x0 + (x1 - x0) * t, py = y0 + (y1 - y0) * t;   // the rift: stars and feathers
            FxPart(k & 1 ? PK_FEATHER : PK_STAR, px, py, -dy * Rnd(-0.8f, 0.8f), dx * Rnd(-0.8f, 0.8f), 40, 1.0f, k & 1 ? C_PINK : 0xC8F0FF, (int)(t * 16), 0); }
        int hit = HitLine(caster, x0, y0, x1, y1, 14, dmg);
        if (hit) { extern void MagicAddCorruptionPct(double); MagicAddCorruptionPct(rank >= 2 ? -35 : -20); }
        FxCircleAt(FxFamilyOf("madoka"), x0, y0, 1.2f, 30, C_WHITE, true, 0);
        SfxPlay("space_arrow", 0.9);
        break;
    }
    case 367: {   // Black Feathers: a fan of black feathers flung forward; each stops at the first enemy or wall
        int n = rank >= 2 ? 24 : 16;
        float dx, dy; AimDir(caster, &dx, &dy); float base = atan2f(dy, dx);
        for (int i = 0; i < n; i++) {
            float a = base + (i - (n - 1) / 2.f) * (1.2f / n), fx = cosf(a), fy = sinf(a);
            float x0 = cx + fx * 8, y0 = cy - 10, x1 = x0 + fx * 9 * TILE, y1 = y0 + fy * 9 * TILE;
            Later(i / 4, caster, [x0, y0, x1, y1, fx, fy, P, i](void* c) {
                float ex = x1, ey = y1; CutLine(x0, y0, &ex, &ey);
                void* e[8]; int m = EnemiesOnLine(x0, y0, ex, ey, 5, e, 8);
                void* first = nullptr; float best = 1e9f;
                for (int k = 0; k < m; k++) { float d = (PosX(e[k]) - x0) * fx + (PosY(e[k]) - 6 - y0) * fy; if (d < best) { best = d; first = e[k]; } }
                if (first) { ex = x0 + fx * best; ey = y0 + fy * best; }
                float L = sqrtf((ex - x0) * (ex - x0) + (ey - y0) * (ey - y0)); int dur = (int)(L / 7) + 1;
                FxPart(PK_FEATHER, x0, y0, (ex - x0) / dur, (ey - y0) / dur, dur, 1.2f, i % 3 ? 0x281428 : 0x6E1E5A, 0, 0);
                if (first) { DealDamage(c, first, 0.4 * P, 0); StatusApply(ST_CURSE, first, c, 180, 0.08 * P); }
                Later(dur, c, [ex, ey, first](void*) { FxSparks(ex, ey, first ? 4 : 2, 1.2f, 12, 0x6E1E5A, 0, 0.04f); });
            });
        }
        FxCircleAt(FxFamilyOf("witch"), cx, cy, 1.0f, 30, 0x8C3C78, true, 0);
        SfxPlay("feathers", 0.85);
        break;
    }
    case 370: {   // Ascension: pale pink pillars lift every enemy around the target into the sky, frozen, then they fall
        float tx, ty; if (!(caster == PlayerInst() && AimPoint(caster, &tx, &ty))) TargetPos(caster, target, &tx, &ty);
        int hold = rank >= 2 ? 180 : 120; double dmg = (rank >= 2 ? 2.0 : 1.5) * P;
        void* e[24]; int n = EnemiesReached(tx, ty, 4 * TILE, e, 24);
        int ids[24]; for (int i = 0; i < n; i++) { ids[i] = InstId(e[i]); StatusApply(ST_TIMESTOP, e[i], caster, hold, 0);
            float ex = PosX(e[i]), ey = PosY(e[i]); FxBeam(ex, ey - 140, ex, ey + 2, 12, hold, 0xE6C8FF, 0); FxBeam(ex, ey - 140, ex, ey + 2, 4, hold, C_WHITE, 0); FxGlow(ex, ey - 10, 10, hold, 0xE6C8FF, 0); }
        FxCircleAt(FxFamilyOf("witch"), tx, ty, 3.2f, hold + 20, 0xE6C8FF, false, 0);
        for (int k = 0; k < 14; k++) FxPart(PK_FEATHER, tx + Rnd(-60, 60), ty - Rnd(40, 120), 0, -0.4f, hold, 1.1f, k & 1 ? 0xE6C8FF : C_WHITE, k * 4, -0.002f);
        std::vector<int> v(ids, ids + n);
        Later(hold, caster, [v, dmg](void* c) {
            for (int id : v) { void* t = WorldInst(id); if (!t || !Alive(t)) continue; float x = PosX(t), y = PosY(t);
                FxBeam(x, y - 100, x, y, 6, 8, C_WHITE, 0); FxRing(x, y, 4, 26, 14, 0xE6C8FF, 0); FxSparks(x, y, 8, 2.2f, 18, C_WHITE, 0, 0.06f); DealDamage(c, t, dmg, 0); }
            SfxPlay("explosion", 0.5, 1.3);
        });
        SfxPlay("ascend", 0.9);
        break;
    }
    case 373: {   // Guillotine of Despair: a giant brass blade drops on the nearest enemy; weak ones are executed
        void* t = EnemyTarget(caster, target);
        float tx, ty; if (t) { tx = PosX(t); ty = PosY(t); } else TargetPos(caster, target, &tx, &ty);
        static int rail = FxSpr("mgfx_rail");
        int id = t ? InstId(t) : -1;
        FxCircleAt(FxFamilyOf("homura"), tx, ty - 70, 1.4f, 40, C_BRASS, true, 0);
        for (int k = 0; k < 8; k++) if (rail >= 0 && FxPut(rail, tx, ty - 70 - k * 12.f, 30, 1.6f, 90, C_BRASS, 1, 0, true, true)) FxPutEx(1, 0, 1, 1, 0, 0, 0, 0, false);
        for (int k = 0; k < 6; k++) Later(24 + k, caster, [tx, ty, k](void*) { FxBeam(tx - 24, ty - 70 + k * 12.f, tx + 24, ty - 66 + k * 12.f, 7, 4, C_WHITE, 0); });
        double exec = rank >= 2 ? 0.25 : 0.15;
        Later(30, caster, [id, tx, ty, P, exec](void* c) {
            FxBeam(tx - 26, ty - 8, tx + 26, ty - 4, 9, 8, C_BRASS, 0); FxSparks(tx, ty - 6, 20, 3.0f, 22, C_BRASS, 0, 0.12f); FxRing(tx, ty, 4, 40, 16, 0x6E1E5A, 0);
            SfxPlay("guillotine", 1.0);
            void* tt = id >= 0 ? WorldInst(id) : nullptr;
            extern bool KitIsBoss(void*);
            if (tt && Alive(tt)) {
                double hp = WorldReal(tt, V_HEALTH, 0), mx = WorldReal(tt, V_HEALTHMAX, 1);
                if (!KitIsBoss(tt) && hp - 2.5 * P <= mx * exec) { DealDamage(c, tt, hp + mx, 0); FxWorld(FXW_DARKBURST, tx, ty, 1.2f, 30, 0x6E1E5A); DLog("SPELL: Guillotine executes %d", id); }
                else DealDamage(c, tt, 2.5 * P, 0);
            }
            HitArea(c, tx, ty, 1.2f * TILE, 0.6 * P);
        });
        break;
    }
    case 376: {   // Wide Area Protection: a huge pink round shield around you; it absorbs hits and pushes enemies away
        extern void KitGuardStart(int, int);
        int hits = rank >= 2 ? 8 : 5, fr = 8 * 60;
        KitGuardStart(hits, fr);
        FxCircleAt(FxFamilyOf("nanoha"), cx, cy - 10, 2.0f, fr, C_PINK, true, 0);
        FxRing(cx, cy - 10, 6, 40, 20, C_PINK, 0); FxRing(cx, cy - 10, 6, 34, 20, C_WHITE, 3); FxGlow(cx, cy - 10, 40, 24, C_PINK, 0);
        void* e[16]; int n = EnemiesReached(cx, cy - 6, 3 * TILE, e, 16);
        for (int i = 0; i < n; i++) {   // push back (only where the way is clear)
            float ex = PosX(e[i]), ey = PosY(e[i]), dx = ex - cx, dy = ey - cy, d = sqrtf(dx * dx + dy * dy); if (d < 1) { dx = 1; d = 1; }
            float nx = ex + dx / d * 24, ny = ey + dy / d * 24;
            if (LosClear(ex, ey - 4, nx, ny - 4)) { *(float*)((char*)e[i] + 0xB4) = nx; *(float*)((char*)e[i] + 0xB8) = ny; }
            StatusApply(ST_BIND, e[i], caster, 40, 0);
        }
        SfxPlay("wide_guard", 0.85);
        break;
    }
    case 379: {   // Zamber Breaker: a giant lightning blade; eight cuts through everything in front (walls too)
        float dx, dy; AimDir(caster, &dx, &dy);
        float x0 = cx, y0 = cy - 8, x1 = x0 + dx * 7 * TILE, y1 = y0 + dy * 7 * TILE;
        double per = (rank >= 2 ? 0.65 : 0.5) * P;
        static int slash = FxSpr("mgfx_slash");
        FxCircleAt(FxFamilyOf("fate"), cx, cy, 1.6f, 70, C_GOLD, false, 0);
        FxBeam(cx, cy - 8, cx + dx * 20 - dy * 30, cy - 8 + dy * 20 + dx * 30, 6, 20, C_GOLD, 0);   // the blade raised
        for (int h = 0; h < 8; h++) Later(14 + h * 5, caster, [x0, y0, x1, y1, dx, dy, per, h](void* c) {
            float sw = (h & 1 ? 1 : -1) * 24.f;
            FxBeam(x0 - dy * sw, y0 + dx * sw, x1 + dy * sw * 0.3f, y1 - dx * sw * 0.3f, 7, 8, C_GOLD, 0);
            FxBeam(x0 - dy * sw, y0 + dx * sw, x1 + dy * sw * 0.3f, y1 - dx * sw * 0.3f, 2.5f, 8, C_WHITE, 0);
            if (slash >= 0 && FxPut(slash, (x0 + x1) / 2, (y0 + y1) / 2, 10, 2.6f, Deg(dx, dy) + (h & 1 ? 30 : -30), C_GOLD, 1, 0, false, true)) FxPutEx(0.6f, 4, 1, 1, 0, 0, 0, 0, false);
            for (int k = 0; k < 3; k++) { float t = Rnd(0.2f, 1); FxPart(PK_BOLT, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, 0, 0, 10, 1.4f, C_GOLD, 0, 0); }
            SfxPlay("riot_slash", 0.6, 0.85, 0.1);
            HitLine(c, x0, y0, x1, y1, 22, per, h == 7 ? ST_PARALYZE : -1, 120);
        });
        Later(56, caster, [x1, y1](void*) { FxWorld(FXW_BOLT, x1, y1, 1.6f, 24, C_GOLD); FxRing(x1, y1, 6, 50, 20, C_GOLD, 0); SfxPlay("thunder", 0.9, 0.9); });
        SfxPlay("zamber_breaker", 0.9);
        break;
    }

    // ======== Sayaka Miki / Oktavia / Envoy of the Cycles ========
    case 380: {   // Presto Slash: step-dash forward (blocked by walls) + rapid aqua cutlass slashes, healing 1% max HP per slash hit
        float dx, dy; AimDir(caster, &dx, &dy);
        float step = 2.6f * TILE, d = LosDist(cx, cy - 6, cx + dx * step, cy - 6 + dy * step);
        if (d < step) step = d > 6 ? d - 6 : 0;
        float nx = cx + dx * step, ny = cy + dy * step;
        FxBeam(cx, cy - 8, nx, ny - 8, 5, 10, C_AQUA, 0); FxBeam(cx, cy - 8, nx, ny - 8, 1.8f, 10, C_WHITE, 0);
        for (int i = 0; i < 6; i++) FxPart(PK_STAR, cx + (nx - cx) * i / 5.f, cy - 8 + (ny - cy) * i / 5.f, Rnd(-0.3f, 0.3f), -0.3f, 16, 0.9f, C_AQUA, i, 0);
        if (!replay && step > 1 && caster == PlayerInst()) { *(float*)((char*)caster + 0xB4) = nx; *(float*)((char*)caster + 0xB8) = ny; }
        bool okv = caster == PlayerInst() && AdvOktavia(), env = caster == PlayerInst() && AdvEnvoySayaka();
        int slashes = (rank >= 2 ? 4 : 3) + (caster == PlayerInst() && WpnHasCutlass() ? 1 : 0);
        float rad = (okv || env ? 2.6f : 2.1f) * TILE, base = atan2f(dy, dx);
        static int slashSpr = FxSpr("mgfx_slash");
        for (int k = 0; k < slashes; k++) Later(k * 4, caster, [dx, dy, base, rad, P, k, okv](void* c) {
            float sx = PosX(c) + dx * 10, sy = PosY(c) - 6 + dy * 10;
            int col = okv && (k & 1) ? C_SEA : C_AQUA;
            float ang = Deg(dx, dy) + (k & 1 ? 38.f : -38.f);
            if (slashSpr >= 0 && FxPut(slashSpr, sx, sy, 9, 1.7f, ang, col, 1, 0, false, true)) FxPutEx(0.6f, 3, 1, 1, 0, 0, 0, k & 1 ? 7.f : -7.f, false);
            for (int q = 0; q <= 4; q++) { float a = base - 0.9f + q * 0.45f; FxBeam(PosX(c) + cosf(a) * 6, PosY(c) - 6 + sinf(a) * 6, PosX(c) + cosf(a) * rad, PosY(c) - 6 + sinf(a) * rad, 1.8f, 6, q & 1 ? C_WHITE : col, 0); }
            SfxPlay("sayaka_slash", 0.65, 1.0 + k * 0.06, 0.06);
            void* e[24]; int n = EnemiesReached(PosX(c), PosY(c) - 6, rad + 6, e, 24); bool hitAny = false;
            for (int i = 0; i < n; i++) {
                float ex = PosX(e[i]) - PosX(c), ey = PosY(e[i]) - 6 - (PosY(c) - 6), dist = hypotf(ex, ey), da = atan2f(ey, ex) - base;
                while (da > 3.1416f) da -= 6.2832f; while (da < -3.1416f) da += 6.2832f;
                if (dist <= 20.f || fabsf(da) <= 1.15f) {
                    DealDamage(c, e[i], 0.55 * P, 0); hitAny = true;
                    FxSparks(PosX(e[i]), PosY(e[i]) - 6, 5, 1.8f, 12, col, 0, 0.04f);
                }
            }
            if (hitAny) DealHeal(c, c, WorldReal(c, V_HEALTHMAX, 30) * 0.01);
        });
        if (okv || env) Later(slashes * 4 + 2, caster, [dx, dy, rad, P, okv](void* c) {
            float sx = PosX(c) + dx * 14, sy = PosY(c) - 6 + dy * 14;
            int col = okv ? C_CRIMSON : C_WHITEGOLD;
            if (slashSpr >= 0 && FxPut(slashSpr, sx, sy, 12, 2.3f, Deg(dx, dy), col, 1, 0, false, true)) FxPutEx(0.5f, 4, 1, 1, 0, 0, 0, 0, false);
            FxRing(sx, sy, 4, rad, 14, col, 0); SfxPlay("sayaka_slash", 0.85, 0.8, 0.04);
            HitArea(c, sx, sy + 6, rad * 0.85f, 0.80 * P);
        });
        break;
    }
    case 381: {   // Sword Rondo: orbiting cutlasses that slice adjacent enemies and fire on melee swings
        if (replay) break;
        extern void KitRondoStart(int, int, double);
        bool adv = caster == PlayerInst() && (AdvOktavia() || AdvEnvoySayaka());
        int blades = (rank >= 2 ? 6 : 4) + (adv ? 2 : 0);
        KitRondoStart(blades, 8 * 60, P);
        FxRing(cx, cy - 8, 6, 30, 22, C_AQUA, 0); FxGlow(cx, cy - 8, 22, 20, C_SEA, 0);
        for (int k = 0; k < blades; k++) { float a = k * 6.2832f / blades; FxPart(PK_STAR, cx + cosf(a) * 20, cy - 8 + sinf(a) * 14, 0, -0.3f, 24, 1.1f, C_WHITE, k * 2, 0); }
        break;
    }
    case 382: {   // Pain Suppression: 8s (10s advanced) ST_PAINLESS (+25% dmg, +3 DEF/SPD, 4% HP/s, slow/bind immune)
        if (replay) break;
        bool okv = caster == PlayerInst() && AdvOktavia(), env = caster == PlayerInst() && AdvEnvoySayaka();
        int sec = (okv || env) ? 10 : 8;
        StatusCleanse(caster);
        StatusApply(ST_PAINLESS, caster, caster, sec * 60, 0.04);
        if (!env && caster == PlayerInst()) MagicAddCorruptionPct(6.0);
        FxRing(cx, cy - 8, 4, 38, 24, C_AQUA, 0); FxRing(cx, cy - 8, 34, 8, 18, okv ? C_CRIMSON : C_WHITE, 4);
        FxGlow(cx, cy - 8, 24, 26, C_SEA, 0);
        for (int k = 0; k < 14; k++) { float a = k * 0.4488f; FxPart(PK_SHARD, cx + cosf(a) * 12, cy - 8 + sinf(a) * 8, cosf(a) * 1.1f, -Rnd(0.4f, 1.1f), 32, 0.9f, k & 1 ? C_AQUA : C_WHITE, k, 0.02f); }
        break;
    }
    case 383: {   // Wheel of Fate: rolls 1 (rank 2: 2) giant dark-gold wheel straight through walls, crushing & knocking back
        float dx, dy; AimDir(caster, &dx, &dy);
        int wheels = rank >= 2 ? 2 : 1;
        double tickDmg = (rank >= 2 ? 0.25 : 0.30) * P;   // 6 ticks -> 180% INT (1 wheel) or 150% INT x 2 wheels
        static int wheelSpr = FxSpr("mgfx_wheel");
        for (int w = 0; w < wheels; w++) {
            float off = wheels == 1 ? 0.f : (w == 0 ? -10.f : 10.f);
            float sx = cx - dy * off, sy = cy - 6 + dx * off;
            if (wheelSpr >= 0 && FxPut(wheelSpr, sx, sy, 38, 1.55f, 0, C_WHITE, 1, w * 4, false, true))
                FxPutEx(0.6f, 5, 1, 1, dx * 3.8f, dy * 3.8f, 0, 16.f, false);
            for (int t = 0; t < 6; t++) Later(w * 4 + 4 + t * 6, caster, [sx, sy, dx, dy, tickDmg, t](void* c) {
                float px = sx + dx * (t + 1) * 22.f, py = sy + dy * (t + 1) * 22.f;
                FxRing(px, py, 4, 22, 12, t & 1 ? C_GOLD : C_CRIMSON, 0);
                FxSparks(px, py, 6, 2.0f, 14, t & 1 ? C_GOLD : C_SEA, 0, 0.05f);
                void* e[16]; int n = EnemiesNear(px, py, 1.5f * TILE, e, 16);
                for (int i = 0; i < n; i++) {
                    DealDamage(c, e[i], tickDmg, 0);
                    extern bool KitIsBoss(void*);
                    if (!KitIsBoss(e[i])) {
                        float ex = PosX(e[i]), ey = PosY(e[i]), nx = ex + dx * 8.f, ny = ey + dy * 8.f;
                        if (LosClear(ex, ey - 4, nx, ny - 4)) { *(float*)((char*)e[i] + 0xB4) = nx; *(float*)((char*)e[i] + 0xB8) = ny; }
                    }
                }
                if (t % 2 == 0) SfxPlay("oktavia_wheel", 0.55, 0.95 + t * 0.04, 0.05);
            });
        }
        break;
    }
    case 384: {   // Orchestra: summon 3 Orchestra familiars + Sonic haste for 6s / 9s
        if (replay) break;
        extern int FamiliarSummon(int, int, int, bool);
        FamiliarSummon(384, 3, 3, rank >= 2);
        StatusApply(ST_SONIC, caster, caster, (rank >= 2 ? 9 : 6) * 60, 0);
        FxCircleAt(FxFamilyOf("witch"), cx, cy, 2.0f, 50, C_GOLD, false, 0);
        for (int k = 0; k < 14; k++) { float a = k * 0.4488f; FxPart(PK_SHARD, cx + cosf(a) * 18, cy - 10 + sinf(a) * 12, cosf(a) * 0.7f, -0.6f, 44, 1.1f, k & 1 ? C_GOLD : C_CRIMSON, k * 2, 0); }
        break;
    }
    case 385: {   // Lovestruck Cleave: wide front knight greatsword arc, 260% INT + 5s Curse, +35% vs afflicted, 15% lifesteal
        float dx, dy; AimDir(caster, &dx, &dy);
        float base = atan2f(dy, dx), rad = 3.5f * TILE;
        static int slashSpr = FxSpr("mgfx_slash");
        if (slashSpr >= 0 && FxPut(slashSpr, cx + dx * 18, cy - 8 + dy * 18, 16, 2.8f, Deg(dx, dy), C_CRIMSON, 1, 0, false, true)) FxPutEx(0.5f, 4, 1, 1, 0, 0, 0, 4, false);
        if (slashSpr >= 0 && FxPut(slashSpr, cx + dx * 20, cy - 8 + dy * 20, 14, 2.4f, Deg(dx, dy), C_GOLD, 0.9f, 2, false, true)) FxPutEx(0.5f, 4, 1, 1, 0, 0, 0, -4, false);
        for (int k = 0; k <= 10; k++) { float a = base - 1.25f + k * 0.25f; FxBeam(cx + cosf(a) * 10, cy - 6 + sinf(a) * 10, cx + cosf(a) * rad, cy - 6 + sinf(a) * rad, 2.8f, 10, k & 1 ? C_GOLD : C_CRIMSON, k / 2); }
        FxCircleAt(FxFamilyOf("witch"), cx, cy, 1.6f, 36, C_CRIMSON, false, 0);
        void* e[32]; int n = EnemiesReached(cx, cy - 6, rad + 8, e, 32);
        double totalDealt = 0;
        for (int i = 0; i < n; i++) {
            float ex = PosX(e[i]) - cx, ey = PosY(e[i]) - 6 - (cy - 6), dist = hypotf(ex, ey), da = atan2f(ey, ex) - base;
            while (da > 3.1416f) da -= 6.2832f; while (da < -3.1416f) da += 6.2832f;
            if (dist <= 22.f || fabsf(da) <= 1.25f) {
                bool aff = StatusHas(e[i], ST_CURSE) || StatusHas(e[i], ST_SLOW) || StatusHas(e[i], ST_BIND) || StatusHas(e[i], ST_TIMESTOP);
                double d = 2.60 * P * (aff ? 1.35 : 1.0);
                DealDamage(caster, e[i], d, 0); totalDealt += d;
                StatusApply(ST_CURSE, e[i], caster, 300, 0.30 * P);
                FxSparks(PosX(e[i]), PosY(e[i]) - 6, 8, 2.2f, 16, C_CRIMSON, 0, 0.05f);
            }
        }
        if (totalDealt > 0) DealHeal(caster, caster, totalDealt * 0.15);
        break;
    }
    case 386: {   // Tidal Cross: twin sacred cutlasses carve an X-wave ahead (2 x 85% / 115% INT), purifies 2% corruption on hit
        float dx, dy; AimDir(caster, &dx, &dy);
        float x0 = cx + dx * 8, y0 = cy - 6 + dy * 8, x1 = x0 + dx * 4.5f * TILE, y1 = y0 + dy * 4.5f * TILE;
        CutLine(x0, y0, &x1, &y1);
        double per = (rank >= 2 ? 1.15 : 0.85) * P;
        static int slashSpr = FxSpr("mgfx_slash");
        for (int s = 0; s < 2; s++) Later(s * 5, caster, [x0, y0, x1, y1, dx, dy, per, s](void* c) {
            float sw = (s ? 14.f : -14.f);
            FxBeam(x0 - dy * sw, y0 + dx * sw, x1 + dy * sw, y1 - dx * sw, 5, 10, C_AQUA, 0);
            FxBeam(x0 - dy * sw, y0 + dx * sw, x1 + dy * sw, y1 - dx * sw, 2, 10, C_WHITEGOLD, 0);
            if (slashSpr >= 0 && FxPut(slashSpr, (x0 + x1) * 0.5f, (y0 + y1) * 0.5f, 10, 2.0f, Deg(dx, dy) + (s ? 35.f : -35.f), s ? C_WHITEGOLD : C_AQUA, 1, 0, false, true))
                FxPutEx(0.6f, 3, 1, 1, 0, 0, 0, 0, false);
            SfxPlay("sayaka_slash", 0.7, s ? 1.18 : 0.96, 0.05);
            int hits = HitLine(c, x0, y0, x1, y1, 16, per);
            if (s == 0 && hits > 0 && c == PlayerInst()) MagicAddCorruptionPct(-2.0);
        });
        if (rank >= 2) Later(12, caster, [x1, y1, P](void* c) {
            FxRing(x1, y1, 4, 2.2f * TILE, 16, C_AQUA, 0); FxGlow(x1, y1, 20, 14, C_WHITEGOLD, 0);
            for (int k = 0; k < 10; k++) { float a = k * 0.6283f; FxPart(PK_STAR, x1, y1, cosf(a) * 1.8f, sinf(a) * 1.4f, 22, 1.0f, k & 1 ? C_AQUA : C_WHITEGOLD, 0, 0.03f); }
            HitArea(c, x1, y1 + 6, 2.0f * TILE, 0.65 * P);
        });
        break;
    }
    case 387: {   // Mermaid Concerto: resonant shockwave around you (160% / 220% INT) + 2 Orchestra familiars (+ blessing at rank 2)
        double dmg = (rank >= 2 ? 2.20 : 1.60) * P;
        FxCircleAt(FxFamilyOf("sayaka"), cx, cy, 2.4f, 46, C_WHITEGOLD, false, 0);
        FxRing(cx, cy - 6, 6, 3.8f * TILE, 22, C_AQUA, 0); FxRing(cx, cy - 6, 4, 3.2f * TILE, 18, C_WHITEGOLD, 4);
        FxGlow(cx, cy - 8, 30, 24, C_AQUA, 0);
        for (int k = 0; k < 16; k++) { float a = k * 0.3927f; FxPart(PK_STAR, cx + cosf(a) * 14, cy - 8 + sinf(a) * 10, cosf(a) * 1.8f, sinf(a) * 1.2f - 0.3f, 34, 1.1f, k & 1 ? C_WHITEGOLD : C_AQUA, k, 0.02f); }
        HitArea(caster, cx, cy, 3.6f * TILE, dmg);
        if (!replay) {
            extern int FamiliarSummon(int, int, int, bool);
            FamiliarSummon(384, 2, 3, rank >= 2);
            if (rank >= 2) {
                void* al[16]; int na = AlliesNear(cx, cy, 5 * TILE, al, 16);
                for (int i = 0; i < na; i++) StatusApply(ST_BLESS, al[i], caster, 8 * 60, 0.03);
                StatusApply(ST_BLESS, caster, caster, 8 * 60, 0.03);
            }
        }
        break;
    }
    case 388: {   // Oceanic Redemption: heal 35% max HP, purify 25% corruption, cleanse debuffs, 220% INT in 5 tiles
        if (!replay) {
            DealHeal(caster, caster, WorldReal(caster, V_HEALTHMAX, 30) * 0.35);
            if (caster == PlayerInst()) MagicAddCorruptionPct(-25.0);
            StatusCleanse(caster);
        }
        FxCircleAt(FxFamilyOf("sayaka"), cx, cy, 2.8f, 56, C_AQUA, false, 0);
        FxWorld(FXW_FLASH, cx, cy - 6, 1.8f, 28, C_AQUA);
        FxRing(cx, cy - 6, 6, 5 * TILE, 28, C_WHITEGOLD, 0);
        for (int k = 0; k < 20; k++) { float a = k * 0.3142f; FxPart(PK_STAR, cx + cosf(a) * (10 + (k % 3) * 12), cy - 6 + sinf(a) * 10, cosf(a) * 1.6f, -Rnd(0.6f, 1.5f), 42, 1.2f, k & 1 ? C_AQUA : C_WHITEGOLD, k, 0.01f); }
        HitArea(caster, cx, cy, 5 * TILE, 2.20 * P);
        break;
    }
    case 391: {   // Cutlass Tempest: rain 8 / 12 cutlasses into a forward fan (45% INT each) + 3s / 4s slow field
        int n = rank >= 2 ? 12 : 8, fieldFr = (rank >= 2 ? 4 : 3) * 60;
        float dx, dy; AimDir(caster, &dx, &dy); float base = atan2f(dy, dx);
        static int cutSpr = FxSpr("mgfx_cutlass");
        for (int i = 0; i < n; i++) {
            float a = base + Rnd(-0.65f, 0.65f), dist = Rnd(1.4f, 4.8f) * TILE;
            float tx = cx + cosf(a) * dist, ty = cy - 6 + sinf(a) * dist;
            CutLine(cx, cy - 6, &tx, &ty);
            Later(i * 3, caster, [tx, ty, P, fieldFr, i](void* c) {
                FxBeam(tx + 6, ty - 54, tx, ty, 2.2f, 8, C_AQUA, 0);
                if (cutSpr >= 0 && FxPut(cutSpr, tx, ty - 4, fieldFr, 1.0f, -135.f + Rnd(-10.f, 10.f), C_WHITE, 0.92f, 2, false, false))
                    FxPutEx(1.2f, 4, 1, 1, 0, 0, 0, 0, false);
                FxRing(tx, ty, 2, 16, 12, C_AQUA, 2);
                FxSparks(tx, ty, 5, 1.6f, 12, C_AQUA, 2, 0.05f);
                if (i % 2 == 0) SfxPlay("sayaka_slash", 0.45, 1.3, 0.1);
                HitArea(c, tx, ty + 6, 1.15f * TILE, 0.45 * P, ST_SLOW, 50, 0.70);
            });
        }
        // sword field continues slowing enemies stepping on it
        float fx = cx + dx * 3.0f * TILE, fy = cy - 6 + dy * 3.0f * TILE; CutLine(cx, cy - 6, &fx, &fy);
        for (int t = 30; t < fieldFr; t += 30) Later(t, caster, [fx, fy](void* c) {
            void* e[16]; int m = EnemiesReached(fx, fy, 2.6f * TILE, e, 16);
            for (int i = 0; i < m; i++) StatusApply(ST_SLOW, e[i], c, 40, 0.70);
        });
        break;
    }
    case 394: {   // Finale: Rhapsody Maelstrom (Ultimate, pierces walls): 16 hits of 24% / 32% INT + 2.5s / 3.5s bind
        float tx, ty; if (!(caster == PlayerInst() && AimPoint(caster, &tx, &ty))) TargetPos(caster, target, &tx, &ty);
        double per = (rank >= 2 ? 0.32 : 0.24) * P;
        int bindFr = rank >= 2 ? 210 : 150;
        static int wheelSpr = FxSpr("mgfx_wheel"), slashSpr = FxSpr("mgfx_slash");
        static GmlScript shake = (GmlScript)FindScript("gml_Script_ScreenShake");
        auto doShake = [&](void* c, double sev, double tm) {
            if (!shake || !c) return;
            RValue a[2] = {}, r = {}; a[0].kind = a[1].kind = VALUE_REAL; a[0].real = sev; a[1].real = tm;
            RValue* aa[2] = {&a[0], &a[1]}; shake(c, c, &r, 2, aa); FreeValue(&r);
        };
        doShake(caster, 4.0, 16.0);
        FxWorld(FXW_FLASH, cx, cy - 8, 1.6f, 18, C_CRIMSON);
        FxCircleAt(FxFamilyOf("witch"), tx, ty, 3.4f, 110, C_CRIMSON, false, 0);
        FxCircleAt(FxFamilyOf("sayaka"), tx, ty, 2.6f, 110, C_SEA, false, 4);
        for (int h = 0; h < 16; h++) Later(12 + h * 5, caster, [tx, ty, per, bindFr, h, doShake](void* c) {
            float a = h * 1.9635f + Rnd(-0.2f, 0.2f), r = Rnd(0.4f, 3.0f) * TILE;
            float hx = tx + cosf(a) * r, hy = ty - 6 + sinf(a) * r;
            if (h % 2 == 0) {
                if (wheelSpr >= 0 && FxPut(wheelSpr, hx - cosf(a) * 24, hy - sinf(a) * 24, 14, 1.3f, 0, C_WHITE, 0.95f, 0, false, true))
                    FxPutEx(0.7f, 3, 1, 1, cosf(a) * 3.4f, sinf(a) * 3.4f, 0, 20.f, false);
            } else {
                if (slashSpr >= 0 && FxPut(slashSpr, hx, hy, 10, 2.2f, a * 57.2958f, h % 4 == 1 ? C_CRIMSON : C_GOLD, 1, 0, false, true))
                    FxPutEx(0.6f, 3, 1, 1, 0, 0, 0, 8, false);
            }
            FxBeam(tx + cosf(a) * 4.5f * TILE, ty - 6 + sinf(a) * 4.5f * TILE, tx - cosf(a) * 4.5f * TILE, ty - 6 - sinf(a) * 4.5f * TILE, 3.5f, 7, h & 1 ? C_SEA : C_CRIMSON, 0);
            FxRing(hx, hy, 3, 24, 12, h & 1 ? C_GOLD : C_SEA, 0);
            for (int k = 0; k < 3; k++) FxPart(PK_SHARD, hx, hy, Rnd(-1.8f, 1.8f), Rnd(-1.8f, 1.2f), 20, 1.0f, k & 1 ? C_GOLD : C_CRIMSON, 0, 0.04f);
            if (h % 2 == 0) SfxPlay("oktavia_wheel", 0.55, 0.85 + (h % 5) * 0.08, 0.06);
            else SfxPlay("sayaka_slash", 0.55, 0.8 + (h % 4) * 0.1, 0.06);
            if (h == 15) doShake(c, 5.5, 20.0);
            HitArea(c, tx, ty, 4.5f * TILE, per, h == 0 || h == 15 ? ST_BIND : -1, bindFr, 0);
        });
        SfxPlay("oktavia_finale", 1.0);
        break;
    }
    case 397: {   // Sword Saint Symphony (Ultimate, pierces walls): 12 slashes of 34% / 44% INT + purify 15% / 25% corruption
        float tx, ty; if (!(caster == PlayerInst() && AimPoint(caster, &tx, &ty))) TargetPos(caster, target, &tx, &ty);
        double per = (rank >= 2 ? 0.44 : 0.34) * P;
        static int cutSpr = FxSpr("mgfx_cutlass"), slashSpr = FxSpr("mgfx_slash");
        static GmlScript shake = (GmlScript)FindScript("gml_Script_ScreenShake");
        if (shake) { RValue a[2] = {}, r = {}; a[0].kind = a[1].kind = VALUE_REAL; a[0].real = 4.0; a[1].real = 16.0; RValue* aa[2] = {&a[0], &a[1]}; shake(caster, caster, &r, 2, aa); FreeValue(&r); }
        if (!replay && caster == PlayerInst()) MagicAddCorruptionPct(rank >= 2 ? -25.0 : -15.0);
        FxWorld(FXW_FLASH, cx, cy - 8, 1.6f, 18, C_WHITEGOLD);
        FxCircleAt(FxFamilyOf("sayaka"), tx, ty, 3.4f, 96, C_AQUA, false, 0);
        FxCircleAt(FxFamilyOf("madoka"), tx, ty, 2.4f, 96, C_WHITEGOLD, false, 4);
        for (int h = 0; h < 12; h++) Later(10 + h * 5, caster, [tx, ty, per, h](void* c) {
            float a = h * 0.5236f, sx = tx + cosf(a) * 4.8f * TILE, sy = ty - 6 + sinf(a) * 4.8f * TILE;
            float ex = tx - cosf(a) * 4.8f * TILE, ey = ty - 6 - sinf(a) * 4.8f * TILE;
            FxBeam(sx, sy, ex, ey, 5.0f, 8, h & 1 ? C_WHITEGOLD : C_AQUA, 0);
            FxBeam(sx, sy, ex, ey, 2.0f, 8, C_WHITE, 0);
            if (cutSpr >= 0 && FxPut(cutSpr, sx, sy, 10, 1.4f, Deg(ex - sx, ey - sy) - 45.f, C_WHITE, 1, 0, false, true))
                FxPutEx(1, 0, 1, 1, (ex - sx) / 10.f, (ey - sy) / 10.f, 0, 0, false);
            if (h % 3 == 2 && slashSpr >= 0 && FxPut(slashSpr, tx, ty - 6, 12, 2.6f, a * 57.2958f, C_WHITEGOLD, 1, 0, false, true))
                FxPutEx(0.5f, 4, 1, 1, 0, 0, 0, 6, false);
            for (int k = 0; k < 4; k++) FxPart(PK_STAR, tx + Rnd(-48, 48), ty - 6 + Rnd(-36, 36), 0, -0.4f, 22, 1.0f, k & 1 ? C_AQUA : C_WHITEGOLD, 0, 0);
            SfxPlay("sayaka_slash", 0.65, 0.95 + (h % 6) * 0.07, 0.05);
            HitArea(c, tx, ty, 4.8f * TILE, per);
        });
        SfxPlay("sayaka_symphony", 1.0);
        break;
    }
    }
    return true;
}

void MgLater(int frames, void* caster, std::function<void(void*)> fn) { if (caster) Later(frames, caster, fn); }

// ---- cooldowns: Ability_Data field 21 (frames), counted in the player's steps (pausing freezes them) ----
int g_noCooldown;   // autotest: "nocd 1"
static int s_lastCast[512];   // s_now + 1 of the last cast, 0 = never
bool MgCooldownTake(int ab) {
    if (ab < 0 || ab >= 512) return true;
    extern double AdvCooldownMul(int); int cd = (int)(GGetReal(20, 21, ab) * AdvCooldownMul(ab));
    if (!g_noCooldown && s_lastCast[ab] && s_now + 1 - s_lastCast[ab] < cd) {
        DLog("SPELL: %d on cooldown (%d / %d frames)", ab, s_now + 1 - s_lastCast[ab], cd);
        return false;
    }
    s_lastCast[ab] = s_now + 1;
    return true;
}
void MgCooldownReset(int ab) { if (ab >= 0 && ab < 512) s_lastCast[ab] = 0; }
// remaining cooldown in frames (and the full cooldown) for the HUD buffs
int MgCooldownFrames(int ab, int* total) {
    if (ab < 0 || ab >= 512 || !s_lastCast[ab] || g_noCooldown) return 0;
    extern double AdvCooldownMul(int); int cd = (int)(GGetReal(20, 21, ab) * AdvCooldownMul(ab)), t = s_now + 1 - s_lastCast[ab];
    if (total) *total = cd;
    return cd > 1 && t < cd ? cd - t : 0;
}
// remaining cooldown fraction 0..1 (for the HUD)
double MgCooldownLeft(int ab) {
    if (ab < 0 || ab >= 512 || !s_lastCast[ab]) return 0;
    extern double AdvCooldownMul(int); int cd = (int)(GGetReal(20, 21, ab) * AdvCooldownMul(ab)), t = s_now + 1 - s_lastCast[ab];
    return cd > 1 && t < cd ? 1.0 - t / (double)cd : 0;
}

// ---- aim: the point the player aims at (mouse) in room pixels ----
bool AimPoint(void* p, float* x, float* y) {
    extern bool AutoAim(float*, float*); if (p && AutoAim(x, y)) return true;   // automatic casts aim at their target
    extern bool MouseRoom(double*, double*); double mx, my;
    if (!p || !MouseRoom(&mx, &my)) return false;
    *x = (float)mx; *y = (float)my; return true;
}

// ---- exclusive weapons (weapons.cpp): the basic-attack extras. g_wpnShot marks their damage as a basic attack ----
extern int g_wpnShot;
static void WpnDeal(void* c, void* t, double dmg) { g_wpnShot++; DealDamage(c, t, dmg, 0); g_wpnShot--; }
// the first enemy along the aim within range (cut by walls): returns it, *ex/*ey = where the shot ends
static void* FirstOnAim(void* c, float range, float hw, float* ex, float* ey, float* dxo, float* dyo) {
    float dx, dy; AimDir(c, &dx, &dy); *dxo = dx; *dyo = dy;
    float cx = PosX(c), cy = PosY(c) - 6, mx = cx + dx * 8, my = cy + dy * 8;
    float d = LosDist(cx, cy, mx + dx * range, my + dy * range); if (d < range + 8) range = d - 8 > 0 ? d - 8 : 0;
    void* e[32]; int n = EnemiesOnLine(mx, my, mx + dx * range, my + dy * range, 6, e, 32);
    void* hit = nullptr; float best = 2;
    for (int i = 0; i < n; i++) { float t; SegDist(PosX(e[i]), PosY(e[i]) - 6, mx, my, mx + dx * range, my + dy * range, &t); if (t < best) { best = t; hit = e[i]; } }
    *ex = hit ? PosX(hit) : mx + dx * range; *ey = hit ? PosY(hit) - 6 : my + dy * range;
    return hit;
}
// Raising Heart: a small pink sphere toward the cursor
void MgWeaponBolt(void* c, double dmg) {
    float ex, ey, dx, dy; void* hit = FirstOnAim(c, 12 * TILE, 6, &ex, &ey, &dx, &dy);
    float sx = PosX(c) + dx * 10, sy = PosY(c) - 8 + dy * 10, L = sqrtf((ex - sx) * (ex - sx) + (ey - sy) * (ey - sy));
    int frames = (int)(L / 7) + 1;
    static int orb = FxSpr("Incantation_EnergyMissile_0");
    if (orb >= 0 && FxPut(orb, sx, sy, frames, 0.7f, Deg(dx, dy), C_WHITE, 1, 0, false, true)) FxPutEx(0.7f, 0, 1, 1, dx * 7, dy * 7, 0, 0, false);
    else FxBeam(sx, sy, ex, ey, 2, 6, C_PINK, 0);
    FxGlow(sx, sy, 6, 6, C_PINK, 0);
    SfxPlay("sphere_shot", 0.4, 1.3, 0.1);
    int tid = hit ? InstId(hit) : -1;
    Later(frames, c, [tid, ex, ey, dmg](void* cc) {
        FxSparks(ex, ey, 5, 1.4f, 12, C_PINK, 0, 0.05f); FxRing(ex, ey, 2, 10, 10, C_PINK, 0);
        void* t = tid >= 0 ? WorldInst(tid) : nullptr; if (t && Alive(t)) WpnDeal(cc, t, dmg);
    });
}
// Raising Heart, Exelion: a lance thrust and a burst of magic at its tip
void MgWeaponThrust(void* c, double dmg) {
    float dx, dy; AimDir(c, &dx, &dy);
    float cx = PosX(c), cy = PosY(c) - 6, x1 = cx + dx * 2.5f * TILE, y1 = cy + dy * 2.5f * TILE; CutLine(cx, cy, &x1, &y1);
    FxBeam(cx + dx * 6, cy + dy * 6, x1, y1, 4, 8, C_GOLD, 0); FxBeam(cx + dx * 6, cy + dy * 6, x1, y1, 1.5f, 8, C_WHITE, 0);
    FxRing(x1, y1, 4, 1.5f * TILE, 14, C_PINK, 2); FxGlow(x1, y1, 14, 10, C_PINK, 2); FxSparks(x1, y1, 10, 2.2f, 14, C_PINK, 2, 0.04f);
    SfxPlay("nanoha_shoot", 0.5, 0.8, 0.1);
    void* e[16]; int n = EnemiesOnLine(cx, cy, x1, y1, 7, e, 16); for (int i = 0; i < n; i++) WpnDeal(c, e[i], dmg);
    void* b[16]; int m = EnemiesReached(x1, y1 + 6, 1.5f * TILE, b, 16);
    for (int i = 0; i < m; i++) { bool dup = false; for (int k = 0; k < n; k++) if (e[k] == b[i]) dup = true; if (!dup) WpnDeal(c, b[i], dmg * 0.6); }
}
// the Shield of Time's pistol (stops at walls)
void MgWeaponPistol(void* c, double dmg) { g_wpnShot++; GunShot(c, 2, dmg, false); g_wpnShot--; }
// Bow of the Goddess: three small arrows of light split from the struck enemy toward others in sight
void MgWeaponSplit(void* c, void* from, double dmg) {
    DLog("WPN: split arrows %.1f", dmg);
    float x = PosX(from), y = PosY(from) - 6;
    void* e[16]; int n = EnemiesNear(x, y, 6 * TILE, e, 16), k = 0;
    for (int i = 0; i < n && k < 3; i++) if (e[i] != from && LosTo(x, y, e[i])) {
        float tx = PosX(e[i]), ty = PosY(e[i]) - 6;
        FxBeam(x, y, tx, ty, 1.6f, 8, C_MADOKA, k * 2); FxBeam(x, y, tx, ty, 0.6f, 8, C_WHITE, k * 2);
        FxPart(PK_FEATHER, tx, ty, 0, -0.4f, 24, 1, C_GOLD, k * 2, 0.01f);
        WpnDeal(c, e[i], dmg); k++;
    }
    for (; k < 3; k++) { float a = Rnd(0, 6.283f); FxBeam(x, y, x + cosf(a) * 30, y + sinf(a) * 30, 1.2f, 8, C_MADOKA, k * 2); }
    SfxPlay("madoka_arrow", 0.3, 1.5, 0.1);
}
// Bardiche: a small lightning strike on what the blade hits
void MgWeaponLightning(void* c, void* t, double dmg) {
    DLog("WPN: Bardiche lightning %.1f", dmg);
    float x = PosX(t), y = PosY(t) - 6;
    FxBeam(x + Rnd(-6, 6), y - 40, x, y, 2, 6, C_GOLD, 0); FxBeam(x + Rnd(-6, 6), y - 40, x, y, 0.8f, 6, C_WHITE, 0);
    FxSparks(x, y, 6, 2.0f, 12, 0xFFC864, 0, 0.04f);
    SfxPlay("spark", 0.5, 1.0, 0.12);
    WpnDeal(c, t, dmg);
    if (rand() % 6 == 0) StatusApply(ST_PARALYZE, t, c, 30, 0);
}
// Zamber: a wide sweep of the giant blade in front of the wielder
// Riot Zamber: the off-hand blade's cut, a crisp arc in front matching the 24x24 blade reach
void MgWeaponCut(void* c, double dmg) {
    float dx, dy; AimDir(c, &dx, &dy); float cx = PosX(c), cy = PosY(c) - 6, base = atan2f(dy, dx), R = 2.5f * TILE;
    for (int k = 0; k <= 6; k++) { float a = base - 1.0f + k * 0.333f; FxBeam(cx + cosf(a) * 8, cy + sinf(a) * 8, cx + cosf(a) * R, cy + sinf(a) * R, 1.8f, 6, k & 1 ? C_GOLD : C_WHITE, k); }
    SfxPlay("riot_slash", 0.4, 1.2, 0.1);
    void* e[16]; int n = EnemiesReached(cx, cy + 6, R + 8, e, 16);
    for (int i = 0; i < n; i++) {
        float ex = PosX(e[i]) - cx, ey = PosY(e[i]) - 6 - cy, dist = hypotf(ex, ey), a = atan2f(ey, ex) - base;
        while (a > 3.1416f) a -= 6.2832f; while (a < -3.1416f) a += 6.2832f;
        if (dist <= 22.f || fabsf(a) <= 1.15f) { WpnDeal(c, e[i], dmg); FxSparks(PosX(e[i]), PosY(e[i]) - 6, 4, 1.5f, 10, C_GOLD, 1, 0.04f); }
    }
}
void MgWeaponSlash(void* c, double dmg) {
    DLog("WPN: Zamber sweep %.1f", dmg);
    float dx, dy; AimDir(c, &dx, &dy); float cx = PosX(c), cy = PosY(c) - 6, base = atan2f(dy, dx), R = 2.8f * TILE;
    for (int k = 0; k <= 8; k++) { float a = base - 1.05f + k * 0.2625f; FxBeam(cx + cosf(a) * 10, cy + sinf(a) * 10, cx + cosf(a) * R, cy + sinf(a) * R, 2.5f, 8, k & 1 ? C_GOLD : C_WHITE, k); }
    SfxPlay("riot_slash", 0.6, 0.9, 0.1);
    void* e[24]; int n = EnemiesReached(cx, cy + 6, R + 6, e, 24);
    for (int i = 0; i < n; i++) {
        float ex = PosX(e[i]) - cx, ey = PosY(e[i]) - 6 - cy, a = atan2f(ey, ex) - base;
        while (a > 3.1416f) a -= 6.2832f; while (a < -3.1416f) a += 6.2832f;
        if (fabsf(a) <= 1.15f) { WpnDeal(c, e[i], dmg); FxSparks(PosX(e[i]), PosY(e[i]) - 6, 5, 1.8f, 12, C_GOLD, 2, 0.04f); }
    }
}
// Sword Rondo (381): fires 1 orbiting cutlass along the aim when the player swings a melee weapon (stops at walls)
void MgFireRondoBlade(void* c, double dmg) {
    float ex, ey, dx, dy; void* hit = FirstOnAim(c, 9 * TILE, 7, &ex, &ey, &dx, &dy);
    float sx = PosX(c) + dx * 10, sy = PosY(c) - 8 + dy * 10, L = hypotf(ex - sx, ey - sy);
    int frames = (int)(L / 9.f) + 1;
    static int cutSpr = FxSpr("mgfx_cutlass");
    if (cutSpr >= 0 && FxPut(cutSpr, sx, sy, frames, 1.05f, Deg(dx, dy) - 45.f, C_WHITE, 1, 0, false, true))
        FxPutEx(1, 0, 1, 1, dx * 9.f, dy * 9.f, 0, 0, false);
    FxBeam(sx, sy, ex, ey, 2.2f, 7, C_AQUA, 0);
    SfxPlay("sayaka_slash", 0.5, 1.35, 0.08);
    int tid = hit ? InstId(hit) : -1;
    bool okv = c == PlayerInst() && AdvOktavia(), env = c == PlayerInst() && AdvEnvoySayaka();
    int oldAb = g_curCastAb; g_curCastAb = 381;
    Later(frames, c, [tid, ex, ey, dmg, okv, env](void* cc) {
        FxSparks(ex, ey, 6, 1.8f, 12, C_AQUA, 0, 0.05f); FxRing(ex, ey, 2, 12, 10, C_AQUA, 0);
        void* t = tid >= 0 ? WorldInst(tid) : nullptr;
        if (t && Alive(t)) {
            DealDamage(cc, t, dmg, 0);
            if (okv) StatusApply(ST_SLOW, t, cc, 120, 0.70);
            if (env && cc == PlayerInst()) MagicAddCorruptionPct(-0.5);
        }
    });
    g_curCastAb = oldAb;
}
// Cycle Aria (395): crescent water-music wave on melee swing (stops at walls)
void MgFireAriaWave(void* c, double dmg) {
    float dx, dy; AimDir(c, &dx, &dy);
    float x0 = PosX(c) + dx * 10, y0 = PosY(c) - 6 + dy * 10, x1 = x0 + dx * 3.8f * TILE, y1 = y0 + dy * 3.8f * TILE;
    int oldAb = g_curCastAb; g_curCastAb = 395;
    CutLine(x0, y0, &x1, &y1);
    static int slashSpr = FxSpr("mgfx_slash");
    if (slashSpr >= 0 && FxPut(slashSpr, x0, y0, 12, 1.5f, Deg(dx, dy), C_AQUA, 0.95f, 0, false, true))
        FxPutEx(0.8f, 3, 1, 1, (x1 - x0) / 12.f, (y1 - y0) / 12.f, 0, 0, false);
    FxBeam(x0, y0, x1, y1, 3.0f, 8, C_WHITEGOLD, 0);
    SfxPlay("sayaka_aria", 0.35, 1.4, 0.08);
    HitLine(c, x0, y0, x1, y1, 12, dmg);
    g_curCastAb = oldAb;
}
// Sayaka's Cutlass / Blade of the Cycles: aqua/gold cross-slash in front
void MgWeaponCrossSlash(void* c, double dmg, bool envoy) {
    float dx, dy; AimDir(c, &dx, &dy); float cx = PosX(c), cy = PosY(c) - 6, base = atan2f(dy, dx), R = 2.6f * TILE;
    int col = envoy ? C_WHITEGOLD : C_AQUA;
    static int slashSpr = FxSpr("mgfx_slash");
    for (int s = -1; s <= 1; s += 2)
        if (slashSpr >= 0 && FxPut(slashSpr, cx + dx * 14, cy + dy * 14, 9, 1.6f, Deg(dx, dy) + s * 36.f, s < 0 ? C_AQUA : col, 1, 0, false, true))
            FxPutEx(0.6f, 3, 1, 1, 0, 0, 0, 0, false);
    FxRing(cx + dx * 14, cy + dy * 14, 3, 22, 12, col, 0);
    SfxPlay("sayaka_slash", 0.55, envoy ? 1.25 : 1.1, 0.08);
    void* e[16]; int n = EnemiesReached(cx, cy + 6, R + 6, e, 16);
    for (int i = 0; i < n; i++) {
        float ex = PosX(e[i]) - cx, ey = PosY(e[i]) - 6 - cy, dist = hypotf(ex, ey), a = atan2f(ey, ex) - base;
        while (a > 3.1416f) a -= 6.2832f; while (a < -3.1416f) a += 6.2832f;
        if (dist <= 22.f || fabsf(a) <= 1.15f) { WpnDeal(c, e[i], dmg); FxSparks(PosX(e[i]), PosY(e[i]) - 6, 5, 1.7f, 12, col, 0, 0.04f); }
    }
}
// Wheel Sword of Fate (Oktavia weapon form 2): spinning mini-wheel cut ahead
void MgWeaponWheelCut(void* c, double dmg) {
    float dx, dy; AimDir(c, &dx, &dy);
    float sx = PosX(c) + dx * 20, sy = PosY(c) - 6 + dy * 20;
    CutLine(PosX(c), PosY(c) - 6, &sx, &sy);
    static int wheelSpr = FxSpr("mgfx_wheel");
    if (wheelSpr >= 0 && FxPut(wheelSpr, sx, sy, 14, 0.85f, 0, C_WHITE, 0.95f, 0, false, true))
        FxPutEx(0.7f, 3, 1, 1, dx * 0.8f, dy * 0.8f, 0, 22.f, false);
    FxRing(sx, sy, 3, 20, 12, C_CRIMSON, 0);
    SfxPlay("oktavia_wheel", 0.4, 1.35, 0.1);
    void* e[16]; int n = EnemiesReached(sx, sy + 6, 1.6f * TILE, e, 16);
    for (int i = 0; i < n; i++) { WpnDeal(c, e[i], dmg); FxSparks(PosX(e[i]), PosY(e[i]) - 6, 4, 1.6f, 10, C_GOLD, 0, 0.04f); }
}
