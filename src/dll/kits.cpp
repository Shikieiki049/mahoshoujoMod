// DredMod: the second row of every class (design v2, "six slots"): 12 toggles and 12 passives live here, the 10
// actives in mgspells.cpp. Each kit belongs to a hidden companion class (features.cpp); its ranks come from that
// class's row. The rest of the mod asks this file through a few hooks:
//   toggles (AdvToggle), every player step (KitTick), damage (KitDamageMul / KitIncoming / KitOnPlayerHit),
//   corruption (KitCorruptionMul, KitKillPurifyMul), healing (KitHealMul), statuses (KitTimeStopMul, cursed deaths),
//   familiars (health, deaths, Clara Dolls), Starlight Breaker (residual magic), save / load.
// Walls: auras and automatic shots only reach enemies in sight (LosTo), like every non-ultimate spell.
#include "gml.h"
#include "status.h"
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <functional>

RValue* InstVar(void* inst, int slot);
int InstId(void* inst);
void* PlayerInst();
void* WorldInst(int id);
float PosX(void* inst); float PosY(void* inst);
bool IsEnemy(void* inst); bool Alive(void* inst);
int EnemiesNear(float x, float y, float r, void** out, int max);
int AlliesNear(float x, float y, float r, void** out, int max);
void* NearestVisibleEnemy(float x, float y, float r);
bool LosTo(float x, float y, void* inst); bool LosClear(float x0, float y0, float x1, float y1);
void DealDamage(void* attacker, void* target, double amount, int type);
void DealHeal(void* healer, void* target, double amount);
double WorldReal(void* inst, int slot, double def);
int PlayerClassSlotRank(int id, int slot);
int CompanionOf(int mainCls);
double MagicSpellPowerMul(void* p); double MagicCorruption(); void MagicAddCorruptionPct(double pct); void MagicAddEnergyPct(void* p, double pct);
void MagicOnEnergySpent(double amount);
void FxBeam(float x0, float y0, float x1, float y1, float width, int dur, int col, int delay);
void FxRing(float x, float y, float r0, float r1, int dur, int col, int delay);
void FxGlow(float x, float y, float radius, int dur, int col, int delay);
void FxSparks(float x, float y, int n, float speed, int dur, int col, int delay, float grav);
void FxPart(int kind, float x, float y, float vx, float vy, int dur, float scale, int col, int delay, float grav);
void FxCircleAt(int fam, float x, float y, float scale, int dur, int col, bool top, int delay);
void FxWorld(int kind, float x, float y, float scale, int dur, int col);
int FxFamilyOf(const char* n);
RValue* GlobalSlot(int slot);
extern int g_curCastAb;

enum { V_HEALTH = 861, V_HEALTHMAX = 862, V_ENERGY = 698, V_ENERGYMAX = 705, V_INT = 944, V_TIMEFACTOR = 1210, V_BOSSBAR = 367, G_FLOOR = 65 };
enum { PK_STAR, PK_PETAL, PK_FEATHER, PK_BOLT, PK_SHARD };
enum { C_NANOHA = 112, C_MADOKA = 113, C_HOMURA = 108, C_FATE = 109, C_WITCH = 110, C_HALFWITCH = 111, C_EXCEED = 114,
       C_ULTMADOKA = 115, C_DEVILHOMURA = 116, C_KRIEMHILD = 117, C_HOMULILLY = 118, C_SONIC = 119,
       C_SAYAKA = 132, C_OKTAVIA = 133, C_ENVOYSAYAKA = 134 };
// colours (0xBBGGRR)
enum : int { K_PINK = 0xC878FF, K_NANOHA = 0xB464FF, K_GOLD = 0x46D7FF, K_BLUE = 0xFFC864, K_HOMURA = 0xE66EA0, K_SILVER = 0xDCD2C8,
             K_MADOKA = 0xC08CFF, K_WHITE = 0xFFFFFF, K_DARK = 0x8C3C78, K_RED = 0x3C28C8, K_WHITEGOLD = 0xC8F0FF, K_BLACKPURPLE = 0x501E46,
             K_AQUA = 0xFFE664, K_SEA = 0xDC8C28, K_NAVY = 0x6E2814 };
static const float TILE = 16.f;

// ---- which kit: the main class, the slot in its companion row ----
struct Kit { int ab, main, slot; };
static const Kit kKits[] = {
    {344, C_NANOHA, 0}, {345, C_NANOHA, 1}, {346, C_NANOHA, 2}, {347, C_MADOKA, 0}, {348, C_MADOKA, 1}, {349, C_MADOKA, 2},
    {350, C_HOMURA, 0}, {351, C_HOMURA, 1}, {352, C_HOMURA, 2}, {353, C_FATE, 0}, {354, C_FATE, 1}, {355, C_FATE, 2},
    {356, C_WITCH, 0}, {357, C_WITCH, 1}, {358, C_WITCH, 2}, {359, C_HALFWITCH, 0}, {360, C_HALFWITCH, 1}, {361, C_HALFWITCH, 2},
    {362, C_ULTMADOKA, 0}, {363, C_ULTMADOKA, 1}, {364, C_ULTMADOKA, 2}, {365, C_DEVILHOMURA, 0}, {366, C_DEVILHOMURA, 1}, {367, C_DEVILHOMURA, 2},
    {368, C_KRIEMHILD, 0}, {369, C_KRIEMHILD, 1}, {370, C_KRIEMHILD, 2}, {371, C_HOMULILLY, 0}, {372, C_HOMULILLY, 1}, {373, C_HOMULILLY, 2},
    {374, C_EXCEED, 0}, {375, C_EXCEED, 1}, {376, C_EXCEED, 2}, {377, C_SONIC, 0}, {378, C_SONIC, 1}, {379, C_SONIC, 2},
    {389, C_SAYAKA, 0}, {390, C_SAYAKA, 1}, {391, C_SAYAKA, 2}, {392, C_OKTAVIA, 0}, {393, C_OKTAVIA, 1}, {394, C_OKTAVIA, 2},
    {395, C_ENVOYSAYAKA, 0}, {396, C_ENVOYSAYAKA, 1}, {397, C_ENVOYSAYAKA, 2},
};
int g_kitForceRank;   // autotest "kitrank N": every kit counts as rank N (0 = real ranks)
int KitRank(int ab) {
    for (auto& k : kKits) if (k.ab == ab) {
        int c = CompanionOf(k.main); if (c < 0) return 0;
        if (g_kitForceRank) return g_kitForceRank;
        return PlayerClassSlotRank(c, k.slot);
    }
    return 0;
}
static bool R2(int ab) { return KitRank(ab) >= 2; }

// ---- toggles ----
enum { N_KTOG = 15 };
static const int kTogAb[N_KTOG] = {344, 347, 350, 353, 356, 359, 362, 365, 368, 371, 374, 377, 389, 392, 395};
static bool s_on[N_KTOG];
static int TogIdx(int ab) { for (int i = 0; i < N_KTOG; i++) if (kTogAb[i] == ab) return i; return -1; }
bool KitIsToggle(int ab) { return TogIdx(ab) >= 0; }
bool KitToggleOn(int ab) { int i = TogIdx(ab); return i >= 0 && s_on[i] && KitRank(ab) > 0; }
static double Real(void* p, int s, double d = 0) { RValue* v = p ? InstVar(p, s) : nullptr; return v && (v->kind & 0xFFFFFF) == VALUE_REAL ? v->real : d; }
static double Int(void* p) { return Real(p, V_INT, 5) * MagicSpellPowerMul(p); }
static float Rnd(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }

// toggle on / off: the opening and closing flourishes of design v2
static void ToggleFx(int ab, bool on, void* p) {
    float x = PosX(p), y = PosY(p), cy = y - 8;
    switch (ab) {
    case 344:   // Axel Fin: two pairs of pink-white wings open at the ankles, feathers drifting down
        if (on) { for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 6; k++) FxPart(PK_FEATHER, x + s * 4, y - 2, s * Rnd(0.6f, 1.6f), -Rnd(0.4f, 1.2f), 40, Rnd(0.8f, 1.3f), k & 1 ? K_WHITE : K_PINK, k * 2, 0.03f);
                  FxCircleAt(FxFamilyOf("nanoha"), x, y, 0.7f, 30, K_WHITE, false, 0); FxGlow(x, y - 2, 14, 20, K_PINK, 0); SfxPlay("axel_on", 0.8); }
        break;
    case 347:   // Rose bow: the vines on the bow burst into flowers
        if (on) { for (int k = 0; k < 14; k++) { float a = k * 0.449f; FxPart(PK_PETAL, x + cosf(a) * 6, cy + sinf(a) * 6, cosf(a) * 1.2f, sinf(a) * 1.2f - 0.5f, 36, 1.2f, k & 1 ? K_MADOKA : K_PINK, k, 0.02f); }
                  FxCircleAt(FxFamilyOf("madoka"), x, y, 0.8f, 36, K_WHITE, false, 0); SfxPlay("rose_on", 0.8); }
        break;
    case 350:   // Slow Flow: the hourglass turns, a clock face spreads on the ground
        if (on) { FxCircleAt(FxFamilyOf("homura"), x, y, 2.6f, 60, K_SILVER, false, 0); FxRing(x, y, 6, 5 * TILE, 40, K_HOMURA, 0); SfxPlay("clock_on", 0.8); }
        break;
    case 353:   // Haken: the axe snaps open into a golden scythe with arcs on the blade
        if (on) { FxBeam(x - 10, cy - 14, x + 12, cy + 4, 3, 14, K_GOLD, 0); FxSparks(x, cy, 16, 2.4f, 18, K_BLUE, 0, 0.04f); FxCircleAt(FxFamilyOf("fate"), x, y, 0.8f, 30, K_WHITE, false, 0); SfxPlay("electric_on", 0.8, 1.15); }
        break;
    case 356:   // Witch's Kiss: a black-purple crest of thorns and butterflies under your feet
        if (on) { FxCircleAt(FxFamilyOf("witch"), x, y, 1.8f, 60, K_DARK, false, 0); FxRing(x, y, 4, 4 * TILE, 36, K_RED, 0); for (int k = 0; k < 10; k++) FxPart(PK_SHARD, x + Rnd(-30, 30), y - Rnd(0, 10), Rnd(-0.3f, 0.3f), -Rnd(0.3f, 0.9f), 50, 1.1f, k & 1 ? K_BLACKPURPLE : K_RED, k * 3, -0.005f); SfxPlay("kiss_on", 0.85); }
        break;
    case 359:   // Suppressed Despair: shining chains wrap the soul gem
        if (on) { for (int k = 0; k < 8; k++) { float a = k * 0.785f; FxPart(PK_SHARD, x + cosf(a) * 14, cy + sinf(a) * 8, -cosf(a) * 0.4f, -sinf(a) * 0.3f, 30, 0.9f, K_SILVER, k * 2, 0); }
                  FxRing(x, cy, 16, 4, 24, K_SILVER, 0); SfxPlay("chain_on", 0.8); }
        break;
    case 362:   // Advent: huge white-gold wings, a halo
        if (on) { for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 10; k++) FxPart(PK_FEATHER, x + s * (6 + k * 3), cy - 6 - k * 1.5f, s * 0.3f, -0.2f, 60, 1.4f, k & 1 ? K_WHITEGOLD : K_PINK, k * 2, 0.005f);
                  FxGlow(x, cy - 20, 18, 50, K_WHITEGOLD, 0); FxCircleAt(FxFamilyOf("madoka"), x, y, 2.4f, 60, K_WHITEGOLD, false, 0); SfxPlay("advent_on", 0.9); }
        break;
    case 365:   // Domain: shadow spreading like ink, roses and cobwebs at its edge
        if (on) { FxCircleAt(FxFamilyOf("witch"), x, y, 2.8f, 70, K_BLACKPURPLE, false, 0); FxRing(x, y, 6, 6 * TILE, 50, K_BLACKPURPLE, 0); for (int k = 0; k < 8; k++) FxPart(PK_FEATHER, x + Rnd(-40, 40), y, 0, -Rnd(0.2f, 0.6f), 60, 1.2f, 0x281428, k * 4, -0.003f); SfxPlay("domain_on", 0.9); }
        break;
    case 368:   // Heaven: pillars of pale pink light from the sky
        if (on) { for (int k = 0; k < 6; k++) { float px = x + Rnd(-60, 60); FxBeam(px, y - 160, px, y + 4, 10, 50, 0xE6C8FF, k * 5); } FxGlow(x, cy, 24, 40, 0xE6C8FF, 0); SfxPlay("heaven_on", 0.9); }
        break;
    case 371:   // March: paper music notes over the dolls
        if (on) { for (int k = 0; k < 10; k++) FxPart(PK_SHARD, x + Rnd(-24, 24), cy - Rnd(0, 16), Rnd(-0.3f, 0.3f), -Rnd(0.4f, 0.8f), 50, 1.0f, k & 1 ? K_WHITE : 0x3C3CC8, k * 3, 0); SfxPlay("march_on", 0.85); }
        break;
    case 374:   // Accel Shooter field: pink spheres appear one by one with a "ting"
        if (on) { int n = R2(374) ? 6 : 4; for (int k = 0; k < n; k++) { float a = k * 6.2832f / n; FxGlow(x + cosf(a) * 18, cy + sinf(a) * 12, 6, 24, K_PINK, k * 4); FxRing(x + cosf(a) * 18, cy + sinf(a) * 12, 2, 10, 12, K_WHITE, k * 4); } SfxPlay("accel_on", 0.8); }
        break;
    case 377:   // Flash: golden lightning bursts behind you
        if (on) { for (int k = 0; k < 4; k++) FxBeam(x - 12 + k * 8.f, y - 40, x - 14 + k * 8.f + Rnd(-3, 3), y, 2, 10, K_GOLD, k * 2); FxSparks(x, cy, 14, 2.6f, 16, K_GOLD, 0, 0.03f); SfxPlay("flash_on", 0.85); }
        break;
    case 389:   // Aqua Tempo: water rings and silver sword glints spiral upward
        if (on) { FxCircleAt(FxFamilyOf("sayaka"), x, y, 1.0f, 38, K_AQUA, false, 0); FxRing(x, y, 4, 2.5f * TILE, 26, K_AQUA, 0);
                  for (int k = 0; k < 12; k++) { float a = k * 0.5236f; FxPart(PK_STAR, x + cosf(a) * 10, cy + sinf(a) * 6, cosf(a) * 0.9f, -Rnd(0.6f, 1.3f), 32, 1.0f, k & 1 ? K_AQUA : K_WHITE, k, 0.02f); }
                  SfxPlay("sayaka_tempo", 0.85); }
        break;
    case 392:   // Concert Hall: deep-sea crimson carpet and rotating stave circle
        if (on) { FxCircleAt(FxFamilyOf("witch"), x, y, 2.4f, 66, K_RED, false, 0); FxRing(x, y, 6, 5 * TILE, 42, K_SEA, 0);
                  for (int k = 0; k < 12; k++) FxPart(PK_SHARD, x + Rnd(-36, 36), y - Rnd(0, 12), Rnd(-0.3f, 0.3f), -Rnd(0.4f, 0.9f), 50, 1.1f, k & 1 ? K_GOLD : K_RED, k * 2, 0);
                  SfxPlay("oktavia_hall", 0.9); }
        break;
    case 395:   // Cycle Aria: golden-aqua melody rings
        if (on) { FxCircleAt(FxFamilyOf("sayaka"), x, y, 2.0f, 54, K_WHITEGOLD, false, 0); FxRing(x, y, 6, 4.5f * TILE, 36, K_AQUA, 0);
                  for (int k = 0; k < 10; k++) { float a = k * 0.6283f; FxPart(PK_STAR, x + cosf(a) * 16, cy + sinf(a) * 10, cosf(a) * 0.6f, -0.5f, 44, 1.1f, k & 1 ? K_WHITEGOLD : K_AQUA, k * 2, 0); }
                  SfxPlay("sayaka_aria", 0.85); }
        break;
    }
    if (!on) {   // closing: light gathering back into the body
        int col = ab == 356 || ab == 365 || ab == 392 ? K_DARK : ab == 350 ? K_HOMURA : ab == 353 || ab == 377 ? K_GOLD : ab == 389 || ab == 395 ? K_AQUA : K_PINK;
        for (int k = 0; k < 10; k++) { float a = k * 0.628f, r = 26; FxPart(PK_STAR, x + cosf(a) * r, cy + sinf(a) * r * 0.7f, -cosf(a) * r / 18, -sinf(a) * r * 0.7f / 18, 18, 0.9f, col, k, 0); }
        SfxPlay("toggle_off", 0.7);
    }
}
bool KitToggle(int ab) {
    int i = TogIdx(ab); void* p = PlayerInst();
    if (i < 0 || !p) return false;
    if (KitRank(ab) <= 0) return true;
    if (!s_on[i] && Real(p, V_ENERGY) <= 0) return true;   // nothing to drain
    s_on[i] = !s_on[i];
    ToggleFx(ab, s_on[i], p);
    DLog("KIT: toggle %d %s", ab, s_on[i] ? "on" : "off");
    return true;
}

// energy drained by the toggles every second (pct of the maximum); it counts as spent (corruption / curse)
static bool Drain(void* p, double pct) {
    RValue* e = InstVar(p, V_ENERGY); double em = Real(p, V_ENERGYMAX);
    if (!e || (e->kind & 0xFFFFFF) != VALUE_REAL || em <= 0) return false;
    double a = em * pct / 100; if (a > e->real) a = e->real;
    e->real -= a; if (a > 0) MagicOnEnergySpent(a);
    return e->real > 0.01;
}
static double TogDrain(int ab) {
    switch (ab) { case 344: case 365: case 371: case 377: case 389: return 1; case 350: case 362: case 374: case 392: case 395: return 1.5; case 356: case 368: return 2; }
    return 0;   // 347 / 353 / 359: no drain (they cost in other ways)
}

// ---- state ----
static double s_residual;        // Magic Gathering
static int s_prayerReady = 1, s_prayerAt;   // Gentle Prayer
static int s_loopFloor = -1, s_invuln;      // Countless Loops: floor of the last save, invincible frames
static int s_reasonAt = -100000;            // Lingering Reason
static int s_devour, s_devourFloor = -1; static double s_hmWritten = -1;   // Grief That Devours: bonus health
static float s_lastX, s_lastY, s_moved;     // Flash Strike
static int s_frame;
static int s_guardHits, s_guardUntil;       // Wide Area Protection (mgspells.cpp casts it)
static int s_barrierUntil; static float s_barrierX, s_barrierY;   // Guardian Barrier
static int s_rondoBlades, s_rondoUntil; static double s_rondoPow;   // Sword Rondo (381)
static int Floor() { RValue* f = GlobalSlot(G_FLOOR); return f && (f->kind & 0xFFFFFF) == VALUE_REAL ? (int)f->real : -1; }

void KitReset() { for (bool& b : s_on) b = false; s_residual = 0; s_prayerReady = 1; s_loopFloor = -1; s_invuln = 0; s_devour = 0; s_devourFloor = -1; s_hmWritten = -1; s_guardHits = 0; s_barrierUntil = 0; s_rondoBlades = 0; s_rondoUntil = 0; }
void KitSave(const char* ini) {
    char b[64]; int m = 0; for (int i = 0; i < N_KTOG; i++) b[m++] = s_on[i] ? '1' : '0'; b[m] = 0;
    WritePrivateProfileStringA("Kits", "Toggles", b, ini);
    snprintf(b, sizeof b, "%.2f", s_residual); WritePrivateProfileStringA("Kits", "Residual", b, ini);
}
void KitLoad(const char* ini) {
    char b[64] = {}; GetPrivateProfileStringA("Kits", "Toggles", "000000000000000", b, sizeof b, ini);
    for (int i = 0; i < N_KTOG; i++) s_on[i] = b[i] == '1';
    GetPrivateProfileStringA("Kits", "Residual", "0", b, sizeof b, ini); s_residual = atof(b);
    s_hmWritten = -1; s_devour = 0;
}
void KitGuardStart(int hits, int frames) { s_guardHits = hits; s_guardUntil = s_frame + frames; }
void KitBarrierStart(float x, float y, int frames) { s_barrierX = x; s_barrierY = y; s_barrierUntil = s_frame + frames; }
bool KitBarrierOn() { return s_frame < s_barrierUntil; }
void KitRondoStart(int blades, int frames, double pow) { s_rondoBlades = blades; s_rondoUntil = s_frame + frames; s_rondoPow = pow; }

// ---- Magic Gathering (345): residual magic for Starlight Breaker ----
void KitOnEnergySpent(double amount) {
    int r = KitRank(345); if (r <= 0 || amount <= 0) return;
    double cap = r >= 2 ? 80 : 50; s_residual += amount * (r >= 2 ? 0.3 : 0.2); if (s_residual > cap) s_residual = cap;
}
static double s_sbBonus;   // damage bonus of the Starlight Breaker being cast (absorbed residual)
int KitStarlightCharge(int base) {   // charge frames, and absorbs the residual magic
    int r = KitRank(345); if (r <= 0 || s_residual <= 0) { s_sbBonus = 0; return base; }
    double cap = r >= 2 ? 80 : 50;
    s_sbBonus = s_residual / 100; int cut = (int)(60 * s_residual / cap);
    DLog("KIT: Starlight Breaker absorbs %.1f residual magic (+%.0f%%, charge -%d frames)", s_residual, s_sbBonus * 100, cut);
    s_residual = 0;
    return base - cut > 30 ? base - cut : 30;
}
double KitResidual() { return s_residual; }

// ---- damage ----
static bool IsBoss(void* t) { RValue* v = InstVar(t, V_BOSSBAR); return v && (v->kind & 0xFFFFFF) == VALUE_REAL && v->real != 0; }
bool KitIsBoss(void* t) { return t && IsBoss(t); }
static bool Lightning(int ab) { return ab == 312 || ab == 313 || ab == 314 || ab == 339 || ab == 341 || ab == 355 || ab == 379; }
static bool Near(void* a, void* b, float r) { if (!a || !b) return false; float dx = PosX(a) - PosX(b), dy = PosY(a) - PosY(b); return dx * dx + dy * dy <= r * r; }
// multiplier on a hit: attacker / target instances (may be null), sab = the mod spell it comes from (-1 none)
double KitDamageMul(void* attacker, void* target, bool byP, bool toP, bool spell, bool dot, int sab) {
    void* p = PlayerInst(); if (!p) return 1;
    double m = 1;
    if (byP && target && target != p) {
        if (sab == 196 && s_sbBonus > 0) m *= 1 + s_sbBonus;                                   // Magic Gathering
        if (sab == 195 && StatusHas(target, ST_RESTRICT)) m *= 1.25;                           // Restrict Lock
        if (sab == 306 && KitToggleOn(347)) m *= R2(347) ? 1.35 : 1.2;                          // Rose Bow: Pierce
        if (spell && KitToggleOn(353)) m *= 0.85;                                              // Haken Form
        if (int r = KitRank(354)) {                                                             // Electric Affinity
            if (Lightning(sab)) m *= r >= 2 ? 1.25 : 1.15;
            if (StatusHas(target, ST_PARALYZE)) m *= r >= 2 ? 1.3 : 1.2;
        }
        if (spell && KitToggleOn(359)) m *= R2(359) ? 0.9 : 0.85;                               // Suppressed Despair
        if (int r = KitRank(360)) { double c = MagicCorruption(); if (c > 50) { double b = (c - 50) * (r >= 2 ? 0.004 : 0.003), mx = r >= 2 ? 0.2 : 0.15; m *= 1 + (b > mx ? mx : b); } }   // Brink
        if (int r = KitRank(366)) { double b = MagicCorruption() / 200, mx = r >= 2 ? 0.5 : 0.4; m *= 1 + (b > mx ? mx : b); }   // Love
        if (!spell && !dot && KitToggleOn(377) && s_moved >= 3 * TILE) { m *= R2(377) ? 1.8 : 1.5; s_moved = 0;   // Flash Strike
            FxSparks(PosX(target), PosY(target) - 6, 10, 2.4f, 14, K_GOLD, 0, 0.04f); SfxPlay("riot_slash", 0.6, 1.2); }
        if (int r = KitRank(390)) {   // Hollow Shell: per 5% missing HP, +1.5% / +2.5% damage (up to +30% / +50%)
            double mx = Real(p, V_HEALTHMAX, 1), hp = Real(p, V_HEALTH, mx);
            if (mx > 0 && hp < mx) { int st = (int)((mx - hp) / mx * 20.001); double b = st * (r >= 2 ? 0.025 : 0.015), cap = r >= 2 ? 0.50 : 0.30; m *= 1 + (b > cap ? cap : b); }
        }
        if (KitToggleOn(392)) m *= R2(392) ? 1.25 : 1.15;   // Concert Hall
        if (int r = KitRank(393)) { extern int FamiliarCount(); int fc = FamiliarCount(); if (fc > 3) fc = 3; if (fc > 0) m *= 1 + fc * (r >= 2 ? 0.08 : 0.05); }   // Rusted Knight Armor
        if (int r = KitRank(396)) if (MagicCorruption() < 30.0) m *= r >= 2 ? 1.25 : 1.15;   // Clear Heartbeat
    }
    if (attacker && attacker != p && IsEnemy(attacker) && KitToggleOn(362) && Near(attacker, p, 6 * TILE)) m *= R2(362) ? 0.75 : 0.85;   // Advent
    if (toP && KitToggleOn(368)) m *= R2(368) ? 0.75 : 0.85;                                   // Heaven of Salvation
    if (toP && KitToggleOn(392)) m *= R2(392) ? 0.75 : 0.85;                                   // Concert Hall
    if (toP && !dot) if (int r = KitRank(393)) m *= r >= 2 ? 0.75 : 0.85;                      // Rusted Knight Armor
    if (target && !IsEnemy(target) && KitBarrierOn()) {                                        // Guardian Barrier: allies inside
        float dx = PosX(target) - s_barrierX, dy = PosY(target) - s_barrierY; if (dx * dx + dy * dy <= 3.5f * TILE * 3.5f * TILE) m *= 0.65;
    }
    return m;
}
// a hit about to land on the player (after the multipliers): may be reduced or cancelled. Returns the new amount.
double KitIncoming(void* attacker, double amount, bool dot) {
    void* p = PlayerInst(); if (!p || amount <= 0) return amount;
    float x = PosX(p), y = PosY(p) - 8;
    if (s_invuln > 0) return 0;
    // Rusted Knight Armor (393): close-range attackers take water-pressure and gear-shard thorns
    if (!dot && attacker && attacker != p && IsEnemy(attacker)) if (int r = KitRank(393)) if (Near(attacker, p, 3.0f * TILE)) {
        static int guard, lastThorn;
        if (!guard && s_frame - lastThorn >= 18) {
            lastThorn = s_frame;
            float ax = PosX(attacker), ay = PosY(attacker) - 6;
            FxRing(x, y + 4, 4, 28, 14, K_SEA, 0);
            for (int k = 0; k < 6; k++) { float a = k * 1.0472f; FxPart(PK_SHARD, ax, ay, cosf(a) * 1.6f, sinf(a) * 1.2f, 20, 1.0f, k & 1 ? K_GOLD : K_SEA, 0, 0.04f); }
            SfxPlay("oktavia_wheel", 0.45, 1.35, 0.08);
            int o = g_curCastAb; g_curCastAb = 393;
            guard++; DealDamage(p, attacker, (r >= 2 ? 0.65 : 0.40) * Int(p), 0); guard--;
            g_curCastAb = o;
        }
    }
    // Afterimage (378): with Sonic, a chance to dodge completely
    if (!dot) if (int r = KitRank(378)) if (StatusHas(p, ST_SONIC) && rand() % 100 < (r >= 2 ? 30 : 20)) {
        for (int k = 0; k < 6; k++) FxGlow(x - 4 + k, y, 10 - k, 40 - k * 4, K_GOLD, k);
        FxSparks(x, y, 10, 2.0f, 20, K_GOLD, 0, 0); FxRing(x, y, 2, 20, 14, K_BLUE, 0);
        SfxPlay("afterimage", 0.8);
        if (attacker) StatusApply(ST_BIND, attacker, p, 60, 0);   // fooled by the afterimage for a moment
        DLog("KIT: afterimage dodge");
        return 0;
    }
    // Wide Area Protection (376): the shield takes the hit (up to 40% INT each)
    if (s_guardHits > 0 && s_frame < s_guardUntil) {
        double cap = 0.4 * Int(p), take = amount < cap ? amount : cap;
        s_guardHits--; FxRing(x, y, 30, 38, 12, K_PINK, 0); FxSparks(x + Rnd(-20, 20), y + Rnd(-14, 14), 6, 1.4f, 12, K_WHITE, 0, 0);
        SfxPlay("guard_hit", 0.6, 1, 0.1);
        if (s_guardHits == 0) { FxRing(x, y, 36, 60, 20, K_PINK, 0); SfxPlay("toggle_off", 0.7); }
        return amount - take;
    }
    // Countless Loops (351): a hit may be undone (15% / 25%, not damage over time); a fatal blow is always undone once per floor
    if (int r = KitRank(351)) {
        double hp = Real(p, V_HEALTH);
        bool fatal = amount >= hp && s_loopFloor != Floor();
        bool undo = !dot && amount > 0 && Rnd(0, 1) < (r >= 2 ? 0.25 : 0.15);
        if (fatal || undo) {
            if (fatal) {
                s_loopFloor = Floor();
                RValue* h = InstVar(p, V_HEALTH); double mx = Real(p, V_HEALTHMAX, 10);
                if (h && (h->kind & 0xFFFFFF) == VALUE_REAL) h->real = mx * 0.4 > h->real ? mx * 0.4 : h->real;
                StatusCleanse(p); s_invuln = r >= 2 ? 120 : 60;
                FxWorld(6 /*FXW_FLASH*/, x, y + 8, 1.6f, 30, 0xF0C8E6);
                FxCircleAt(FxFamilyOf("homura"), x, y + 8, 1.6f, 50, K_SILVER, true, 0);
                SfxPlay("rewind", 0.8); SfxPlay("loop_save", 0.7);
            } else { FxRing(x, y - 6, 18, 4, 14, K_HOMURA, 0); SfxPlay("clock_on", 0.35, 1.3, 0.05); }
            for (int k = 0; k < (fatal ? 12 : 6); k++) { float a = k * (fatal ? 0.5236f : 1.0472f); FxPart(PK_SHARD, x + cosf(a) * 30, y + sinf(a) * 20, -cosf(a) * 1.5f, -sinf(a) * 1.0f, 24, 1.0f, K_HOMURA, 0, 0); }
            DLog("KIT: Countless Loops: %s blow (%.1f) undone", fatal ? "a fatal" : "a", amount);
            return 0;
        }
    }
    return amount;
}
// a direct hit of the player on an enemy (weapon or spell, not damage over time)
void KitOnPlayerHit(void* target, bool spell) {
    void* p = PlayerInst(); if (!p || !target) return;
    if (!spell && KitToggleOn(353)) {   // Haken: lightning on the blade, 1% energy back
        static int guard; if (guard) return;
        static DWORD last; DWORD now = GetTickCount(); if (now - last < 120) return; last = now;
        int o = g_curCastAb; g_curCastAb = 353;
        guard++; DealDamage(p, target, (R2(353) ? 0.45 : 0.3) * Int(p), 0); guard--;
        g_curCastAb = o;
        MagicAddEnergyPct(p, 1);
        float x = PosX(target), y = PosY(target) - 6;
        FxBeam(x - 10, y - 10, x + 10, y + 8, 2.5f, 8, K_GOLD, 0); FxSparks(x, y, 6, 2.0f, 12, K_BLUE, 0, 0.04f);
        SfxPlay("lancer", 0.35, 1.4, 0.1);
    }
    if (!spell) if (int r = KitRank(390)) {   // Hollow Shell: melee hits restore energy and purify slight corruption
        static int lastShell;
        if (s_frame - lastShell >= 10) {
            lastShell = s_frame;
            MagicAddEnergyPct(p, r >= 2 ? 2.5 : 1.5);
            MagicAddCorruptionPct(-0.4);
            FxSparks(PosX(target), PosY(target) - 6, 5, 1.6f, 12, K_AQUA, 0, 0.03f);
        }
    }
}
double KitCorruptionMul() {
    double m = 1;
    if (KitToggleOn(356)) m *= 1.25;
    if (KitToggleOn(359)) m *= R2(359) ? 0.5 : 0.6;
    if (int r = KitRank(363)) m *= r >= 2 ? 0.3 : 0.5;
    if (int r = KitRank(396)) m *= r >= 2 ? 0.4 : 0.6;
    return m;
}
double KitKillPurifyMul() { return (KitRank(363) > 0 ? 2.0 : 1.0) * (KitRank(396) >= 2 ? 2.0 : KitRank(396) > 0 ? 1.5 : 1.0); }
bool KitNoCorruptionTier() { return KitRank(366) > 0; }
double KitHealMul(bool byPlayer, void* target) {
    double m = 1;
    if (byPlayer) if (int r = KitRank(348)) m *= r >= 2 ? 1.4 : 1.25;
    if (byPlayer) { extern double WpnHealMul(); m *= WpnHealMul(); }   // Rose Bow
    if (target && StatusHas(target, ST_NOHEAL)) m = 0;
    return m;
}
double KitCooldownMul(int ab) {
    if (ab == 311) if (int r = KitRank(351)) return r >= 2 ? 0.5 : 0.7;
    return 1;
}
double KitTimeStopMul() { int r = KitRank(372); return r >= 2 ? 1.4 : r ? 1.25 : 1; }
int KitRailExtra() { int r = KitRank(372); return r >= 2 ? 60 : r ? 30 : 0; }
// Feeding on Despair (357): an enemy dies cursed by the player
void KitOnCursedDeath(void* target) {
    void* p = PlayerInst(); int r = KitRank(357); if (!p || r <= 0) return;
    DealHeal(p, p, Real(p, V_HEALTHMAX) * (r >= 2 ? 0.05 : 0.03)); MagicAddEnergyPct(p, r >= 2 ? 8 : 5);
    if (target) { float x = PosX(target), y = PosY(target) - 6, px = PosX(p), py = PosY(p) - 8;
        for (int k = 0; k < 8; k++) FxPart(PK_SHARD, x + Rnd(-4, 4), y + Rnd(-4, 4), (px - x) / 26 + Rnd(-0.3f, 0.3f), (py - y) / 26 - 0.3f, 26, 1.0f, k & 1 ? K_BLACKPURPLE : K_RED, k * 2, 0.012f);
        FxGlow(px, py, 8, 30, K_RED, 24); }
    SfxPlay("feast", 0.6, 1, 0.08);
}
// Nest of Familiars (358)
double KitFamiliarHpMul() { int r = KitRank(358); return r >= 2 ? 1.5 : r ? 1.3 : 1; }
void KitOnFamiliarDeath(float x, float y) {
    void* p = PlayerInst(); int r = KitRank(358); if (!p || r <= 0) return;
    DealHeal(p, p, Real(p, V_HEALTHMAX) * (r >= 2 ? 0.08 : 0.05));
    float px = PosX(p), py = PosY(p) - 8;
    for (int k = 0; k < 6; k++) FxPart(PK_SHARD, x, y - 6, (px - x) / 30 + Rnd(-0.4f, 0.4f), (py - y) / 30 - 0.5f, 30, 1.1f, K_WHITE, k * 2, 0.02f);
}
// Grief That Devours the World (369)
void KitOnKill() {
    int r = KitRank(369); if (r <= 0) return;
    int f = Floor(); if (f != s_devourFloor) { s_devourFloor = f; s_devour = 0; }
    int mx = r >= 2 ? 50 : 30; s_devour += r >= 2 ? 2 : 1; if (s_devour > mx) s_devour = mx;
    void* p = PlayerInst(); if (p) { FxGlow(PosX(p), PosY(p) - 8, 12, 20, 0xFFB4FF, 0); }
}
bool KitInvulnerable() { return s_invuln > 0; }

// ---- every player step ----
static void Orbit(void* p, int n, float* sx, float* sy) {
    float x = PosX(p), y = PosY(p) - 10;
    for (int k = 0; k < n; k++) { float a = s_frame * 0.05f + k * 6.2832f / n; sx[k] = x + cosf(a) * 20; sy[k] = y + sinf(a) * 12; }
}
void KitTick(void* p) {
    if (!p) return;
    s_frame++;
    { extern void WpnTick(void*); WpnTick(p); }   // exclusive weapons
    if (s_invuln > 0) s_invuln--;
    float x = PosX(p), y = PosY(p);
    { float dx = x - s_lastX, dy = y - s_lastY, d = sqrtf(dx * dx + dy * dy); if (d < 12) s_moved += d; s_lastX = x; s_lastY = y; }
    bool sec = s_frame % 60 == 0;
    // drains (and switch off when empty)
    if (sec) for (int i = 0; i < N_KTOG; i++) if (s_on[i]) {
        if (KitRank(kTogAb[i]) <= 0) { s_on[i] = false; continue; }
        double d = TogDrain(kTogAb[i]);
        if (d > 0 && !Drain(p, d)) { s_on[i] = false; ToggleFx(kTogAb[i], false, p); DLog("KIT: toggle %d out of energy", kTogAb[i]); }
    }
    // Axel Fin: no slows, feathers from the ankles while moving
    if (KitToggleOn(344)) {
        if (StatusHas(p, ST_BIND)) StatusClear(p, ST_BIND);
        if (StatusHas(p, ST_SLOW)) StatusClear(p, ST_SLOW);
        if (s_frame % 6 == 0) for (int s = -1; s <= 1; s += 2) FxPart(PK_FEATHER, x + s * 4, y - 2, s * 0.4f, -0.3f, 22, 0.7f, s < 0 ? K_PINK : K_WHITE, 0, 0.02f);
    }
    // Magic Gathering: residual magic drifts up around you
    if (s_residual > 1 && s_frame % (s_residual > 40 ? 6 : 14) == 0) FxPart(PK_STAR, x + Rnd(-26, 26), y - Rnd(0, 20), Rnd(-0.1f, 0.1f), -Rnd(0.2f, 0.5f), 50, Rnd(0.5f, 0.9f), K_PINK, 0, 0);
    // Gentle Prayer: below 30% health, Light of Hope is ready at once
    if (int r = KitRank(348)) {
        double hp = Real(p, V_HEALTH), mx = Real(p, V_HEALTHMAX, 1);
        if (!s_prayerReady && s_frame - s_prayerAt >= (r >= 2 ? 1200 : 1800)) s_prayerReady = 1;
        if (s_prayerReady && hp < mx * 0.3 && hp > 0) {
            s_prayerReady = 0; s_prayerAt = s_frame;
            extern void MgCooldownReset(int); MgCooldownReset(307);
            for (int k = 0; k < 16; k++) { float a = k * 0.3927f; FxPart(PK_PETAL, x + cosf(a) * 4, y - 26 + sinf(a) * 4, cosf(a) * 0.8f, sinf(a) * 0.8f, 50, 1.4f, k & 1 ? K_PINK : K_MADOKA, 0, 0); }
            FxGlow(x, y - 26, 16, 40, K_PINK, 0); SfxPlay("prayer", 0.8);
            DLog("KIT: Gentle Prayer: Light of Hope ready");
        }
    }
    // Slow Flow (350): enemies within 5 tiles slowed; the clock face turns
    if (KitToggleOn(350)) {
        if (s_frame % 20 == 0) { void* e[32]; int n = EnemiesNear(x, y, 5 * TILE, e, 32); for (int i = 0; i < n; i++) StatusApply(ST_SLOW, e[i], p, 30, R2(350) ? 0.6 : 0.75); }
        if (s_frame % 90 == 1) FxCircleAt(FxFamilyOf("homura"), x, y, 2.2f, 92, 0xB4A0C8, false, 0);
    }
    // Witch's Kiss (356): curse + slow on enemies in sight
    if (KitToggleOn(356) && s_frame % 30 == 0) {
        float r = (R2(356) ? 5 : 4) * TILE; void* e[32]; int n = EnemiesNear(x, y, r, e, 32);
        for (int i = 0; i < n; i++) if (LosTo(x, y, e[i])) {
            bool fresh = !StatusHas(e[i], ST_CURSE);
            StatusApply(ST_CURSE, e[i], p, 70, (R2(356) ? 0.15 : 0.1) * Int(p)); StatusApply(ST_SLOW, e[i], p, 40, 0.8);
            if (fresh) { float ex = PosX(e[i]), ey = PosY(e[i]) - 10; FxGlow(ex, ey, 6, 30, K_RED, 0); FxPart(PK_PETAL, ex, ey, 0, -0.2f, 30, 1.0f, K_RED, 0, 0); }
        }
        if (s_frame % 120 == 0) FxCircleAt(FxFamilyOf("witch"), x, y, 1.6f, 122, K_DARK, false, 0);
    }
    // Lingering Reason (361)
    if (int r = KitRank(361)) if (MagicCorruption() >= 90 && s_frame - s_reasonAt >= (r >= 2 ? 2700 : 3600)) {
        s_reasonAt = s_frame; MagicAddCorruptionPct(r >= 2 ? -30 : -20);
        FxRing(x, y - 8, 4, 50, 24, K_WHITE, 0); FxGlow(x, y - 8, 26, 20, K_WHITE, 0); FxSparks(x, y - 8, 20, 2.6f, 22, 0x281428, 0, 0);
        SfxPlay("reason", 0.9);
        DLog("KIT: Lingering Reason purified");
    }
    // Advent (362): allies heal; gold-pink motes drift on the ground
    if (KitToggleOn(362)) {
        if (sec) { void* a[16]; int n = AlliesNear(x, y, 6 * TILE, a, 16); for (int i = 0; i < n; i++) DealHeal(p, a[i], Real(a[i], V_HEALTHMAX) * (R2(362) ? 0.015 : 0.01));
                   bool self = false; for (int i = 0; i < n; i++) if (a[i] == p) self = true; if (!self) DealHeal(p, p, Real(p, V_HEALTHMAX) * (R2(362) ? 0.015 : 0.01)); }
        if (s_frame % 5 == 0) FxPart(PK_STAR, x + Rnd(-90, 90), y + Rnd(-50, 30), Rnd(-0.2f, 0.2f), -0.1f, 40, 0.7f, rand() & 1 ? K_WHITEGOLD : K_PINK, 0, 0);
        if (s_frame % 40 == 0) FxGlow(x, y - 26, 6, 42, K_WHITEGOLD, 0);
    }
    // Domain (365): no healing, slow, inside the shadow
    if (KitToggleOn(365) && s_frame % 20 == 0) {
        float r = (R2(365) ? 8 : 6) * TILE; void* e[32]; int n = EnemiesNear(x, y, r, e, 32);
        for (int i = 0; i < n; i++) if (LosTo(x, y, e[i])) { StatusApply(ST_NOHEAL, e[i], p, 30, 0); StatusApply(ST_SLOW, e[i], p, 30, R2(365) ? 0.7 : 0.8); }
        if (s_frame % 100 == 0) FxCircleAt(FxFamilyOf("witch"), x, y, 2.6f, 102, K_BLACKPURPLE, false, 0);
        if (rand() % 3 == 0) FxPart(PK_FEATHER, x + Rnd(-r * 0.7f, r * 0.7f), y + Rnd(-20, 20), 0, -0.3f, 50, 1.0f, 0x281428, 0, -0.003f);
    }
    // Heaven of Salvation (368): enemies pulled slowly toward you (never into a wall), slowed
    if (KitToggleOn(368)) {
        void* e[32]; int n = EnemiesNear(x, y, 8 * TILE, e, 32);
        for (int i = 0; i < n; i++) {
            if (s_frame % 20 == 0) StatusApply(ST_SLOW, e[i], p, 30, 0.75);
            float ex = PosX(e[i]), ey = PosY(e[i]), dx = x - ex, dy = y - ey, d = sqrtf(dx * dx + dy * dy);
            if (d < 20 || IsBoss(e[i])) continue;
            float sx = dx / d * 0.35f, sy = dy / d * 0.35f;
            if (s_frame % 10 == 0 && !LosClear(ex, ey - 4, ex + dx / d * 6, ey - 4 + dy / d * 6)) continue;
            *(float*)((char*)e[i] + 0xB4) = ex + sx; *(float*)((char*)e[i] + 0xB8) = ey + sy;
            if (s_frame % 12 == i % 12) FxBeam(ex, ey - 4, ex, ey - 30, 1.2f, 10, 0xE6C8FF, 0);
        }
    }
    // March of the Nutcracker (371): Clara Dolls faster, following
    if (KitToggleOn(371)) { extern void FamiliarMarch(double speed, int frame); FamiliarMarch(R2(371) ? 1.5 : 1.3, s_frame); }
    // Accel Shooter field (374)
    if (KitToggleOn(374)) {
        int n = R2(374) ? 6 : 4; float sx[6], sy[6]; Orbit(p, n, sx, sy);
        for (int k = 0; k < n; k++) { FxGlow(sx[k], sy[k], 4.5f, 2, K_PINK, 0); if (s_frame % 3 == 0) FxPart(PK_STAR, sx[k], sy[k], 0, 0, 8, 0.4f, K_WHITE, 0, 0); }
        if (sec) for (int k = 0; k < n; k++) {
            void* t = NearestVisibleEnemy(sx[k], sy[k] + 10, 9 * TILE); if (!t) break;
            int id = InstId(t); float fx = sx[k], fy = sy[k]; int o = g_curCastAb; g_curCastAb = 374;
            extern void MgLater(int, void*, std::function<void(void*)>);
            MgLater(k * 6, p, [id, fx, fy](void* c) {
                void* tt = WorldInst(id); if (!tt || !Alive(tt)) return;
                float tx = PosX(tt), ty = PosY(tt) - 6;
                FxBeam(fx, fy, tx, ty, 1.6f, 6, K_PINK, 0); FxGlow(tx, ty, 6, 8, K_PINK, 0); FxSparks(tx, ty, 4, 1.4f, 10, K_WHITE, 0, 0);
                SfxPlay("sphere_shot", 0.35, 1, 0.1);
                DealDamage(c, tt, 0.2 * Int(c), 0);
            });
            g_curCastAb = o;
        }
    }
    // Flash Strike (377): lightning trail while running
    if (KitToggleOn(377) && s_frame % 4 == 0 && s_moved > 0) FxPart(PK_BOLT, x + Rnd(-3, 3), y - Rnd(0, 6), 0, 0, 10, 0.8f, K_GOLD, 0, 0);
    // Sword Rondo (381): orbiting cutlasses slice adjacent enemies
    if (s_rondoBlades > 0 && s_frame < s_rondoUntil) {
        extern void FxSprite(int, float, float, float, float, float, int, bool); extern int NanohaSprite(const char*);
        static int cutSpr = -2; if (cutSpr == -2) cutSpr = NanohaSprite("mgfx_cutlass");
        int n = s_rondoBlades;
        for (int k = 0; k < n; k++) {
            float a = s_frame * 0.08f + k * 6.2832f / n, bx = x + cosf(a) * 22, by = (y - 8) + sinf(a) * 14;
            if (cutSpr >= 0) FxSprite(cutSpr, bx, by, 0.9f, 0.9f, -a * 57.2958f - 45.f, 2, true);
            else FxBeam(bx - sinf(a) * 5, by + cosf(a) * 5, bx + sinf(a) * 5, by - cosf(a) * 5, 2, 2, K_AQUA, 0);
            if (s_frame % 6 == k % 6) FxPart(PK_STAR, bx, by, 0, 0, 8, 0.45f, K_AQUA, 0, 0);
        }
        if (s_frame % 30 == 0) {
            void* e[16]; int m = EnemiesNear(x, y - 6, 1.9f * TILE, e, 16);
            int o = g_curCastAb; g_curCastAb = 381;
            for (int i = 0; i < m; i++) if (LosTo(x, y - 6, e[i])) {
                DealDamage(p, e[i], 0.175 * s_rondoPow, 0);
                FxSparks(PosX(e[i]), PosY(e[i]) - 6, 4, 1.5f, 10, K_AQUA, 0, 0.03f);
            }
            g_curCastAb = o;
            if (m > 0) SfxPlay("sayaka_slash", 0.35, 1.25, 0.08);
        }
    } else s_rondoBlades = 0;
    // Aqua Tempo (389): subtle water ripples while active
    if (KitToggleOn(389) && s_frame % 10 == 0) FxPart(PK_STAR, x + Rnd(-10, 10), y - Rnd(0, 10), Rnd(-0.2f, 0.2f), -0.35f, 20, 0.6f, K_AQUA, 0, 0);
    // Concert Hall (392): crimson stave hall slows enemies in sight
    if (KitToggleOn(392)) {
        float r = (R2(392) ? 6 : 5) * TILE;
        if (s_frame % 20 == 0) { void* e[32]; int n = EnemiesNear(x, y, r, e, 32); for (int i = 0; i < n; i++) if (LosTo(x, y, e[i])) StatusApply(ST_SLOW, e[i], p, 32, 0.75); }
        if (s_frame % 80 == 1) { FxCircleAt(FxFamilyOf("witch"), x, y, R2(392) ? 2.6f : 2.2f, 82, K_RED, false, 0); FxRing(x, y, r * 0.85f, r, 40, K_SEA, 0); }
        if (s_frame % 12 == 0) FxPart(PK_SHARD, x + Rnd(-r * 0.6f, r * 0.6f), y + Rnd(-24, 24), 0, -0.35f, 40, 0.85f, rand() & 1 ? K_GOLD : K_RED, 0, 0);
    }
    // Cycle Aria (395): golden-aqua melody heals nearby allies
    if (KitToggleOn(395)) {
        if (sec) { void* a[16]; int n = AlliesNear(x, y, 5 * TILE, a, 16); for (int i = 0; i < n; i++) DealHeal(p, a[i], Real(a[i], V_HEALTHMAX) * (R2(395) ? 0.015 : 0.01));
                   bool self = false; for (int i = 0; i < n; i++) if (a[i] == p) self = true; if (!self) DealHeal(p, p, Real(p, V_HEALTHMAX) * (R2(395) ? 0.015 : 0.01)); }
        if (s_frame % 8 == 0) FxPart(PK_STAR, x + Rnd(-64, 64), y + Rnd(-40, 24), Rnd(-0.15f, 0.15f), -0.2f, 34, 0.65f, rand() & 1 ? K_AQUA : K_WHITEGOLD, 0, 0);
    }
    // Grief That Devours: the extra maximum health (the game may rebuild HealthMax: then add it again)
    {
        int f = Floor(); if (f != s_devourFloor && s_devour) { s_devour = 0; s_devourFloor = f; }
        RValue* hm = InstVar(p, V_HEALTHMAX);
        static int applied;
        if (hm && (hm->kind & 0xFFFFFF) == VALUE_REAL) {
            if (s_hmWritten < 0 || hm->real != s_hmWritten) applied = 0;   // a fresh value from the game
            if (applied != s_devour) { hm->real += s_devour - applied; applied = s_devour; s_hmWritten = hm->real; }
        }
    }
}
// speed of the player (time factor), Axel Fin / Flash Strike
double KitSpeedMul() {
    double f = 1;
    if (KitToggleOn(344)) f *= R2(344) ? 1.4 : 1.25;
    if (KitToggleOn(377)) f *= 1.4;
    return f;
}
// melee swing callback from Wield_Melee: launches Sword Rondo follow-up blade and Cycle Aria water wave
void KitOnMeleeSwing(void* p) {
    if (!p || p != PlayerInst()) return;
    if (s_rondoBlades > 0 && s_frame < s_rondoUntil) {
        static int lastRondo;
        if (s_frame - lastRondo >= 10) {
            lastRondo = s_frame; s_rondoBlades--;
            extern void MgFireRondoBlade(void*, double);
            MgFireRondoBlade(p, 0.65 * s_rondoPow);
        }
    }
    if (KitToggleOn(395)) {
        static int lastAria;
        if (s_frame - lastAria >= 18) {
            lastAria = s_frame;
            extern void MgFireAriaWave(void*, double);
            MgFireAriaWave(p, (R2(395) ? 0.45 : 0.30) * Int(p));
        }
    }
}
// ---- HUD buff rows: which toggles are on ----
int KitToggleCount() { return N_KTOG; }
int KitToggleAbility(int i) { return i >= 0 && i < N_KTOG ? kTogAb[i] : -1; }
// ---- autotest ----
void KitDebugLog() {
    char b[64]; for (int i = 0; i < N_KTOG; i++) b[i] = s_on[i] ? '1' : '0'; b[N_KTOG] = 0;
    void* p = PlayerInst();
    Log("AT: kits: toggles %s, residual %.1f, devour %d, guard %d, invuln %d, energy %.1f, hp %.1f/%.1f", b, s_residual, s_devour, s_guardHits, s_invuln, Real(p, V_ENERGY), Real(p, V_HEALTH), Real(p, V_HEALTHMAX));
}
