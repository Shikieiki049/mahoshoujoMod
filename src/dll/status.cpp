// DredMod: our own status effects (no vanilla Buff_* objects or icons).
// Each status lives on a character (instance id) for some frames. Effects are applied by the DLL:
//  - time effects through the character's PersonalTimeFactor (bind 0.3, paralysis / time stop 0, sonic 1.35)
//  - damage-over-time / heal-over-time through the game's Damage / Heal scripts, once per second
//  - damage taken multipliers in the Damage hook (StatusDamageMul)
// Icons (sprite mgfx_status, one frame per status) are drawn above the character by fx.cpp.
#include "gml.h"
#include <windows.h>
#include <math.h>
#include <string.h>

RValue* InstVar(void* inst, int slot);
int InstId(void* inst);
void* PlayerInst();
void* WorldInst(int id);
void DealDamage(void* attacker, void* target, double amount, int type);
void DealHeal(void* healer, void* target, double amount);
double WorldReal(void* inst, int slot, double def);
enum { V_TIMEFACTOR = 1210, V_HEALTHMAX = 862, V_ENERGY = 698, V_ENERGYMAX = 705 };

#include "status.h"

struct St { int type, target, src, frames, total; double power; };
static St s_st[256];
static int s_n;

static const char* kName[ST_COUNT] = {"transform", "bind", "paralyze", "timestop", "curse", "bless", "erosion", "sonic", "devilwings", "angelwings", "charge", "slow", "noheal", "restrict", "painless"};
const char* StatusName(int t) { return t >= 0 && t < ST_COUNT ? kName[t] : "?"; }

// time factor each status imposes (-1: none); the lowest wins, sonic only applies if nothing slows
static double TimeOf(int t, double power = 1) {
    switch (t) { case ST_BIND: return 0.3; case ST_PARALYZE: case ST_TIMESTOP: return 0.0; case ST_SONIC: return 1.35; case ST_SLOW: return power > 0 && power < 1 ? power : 0.8; default: return -1; }
}
void StatusApply(int type, void* target, void* src, int frames, double power) {
    if (!target || frames <= 0) return;
    if ((type == ST_BIND || type == ST_SLOW) && StatusHas(target, ST_PAINLESS)) return;   // Pain Suppression: immune to slow and bind
    if (type == ST_TIMESTOP && src && src == PlayerInst() && target != src) { extern double KitTimeStopMul(); extern int WpnTimeStopExtra(); frames = (int)(frames * KitTimeStopMul()) + WpnTimeStopExtra(); }
    int tid = InstId(target);
    for (int i = 0; i < s_n; i++)
        if (s_st[i].type == type && s_st[i].target == tid) {   // refresh: keep the longer duration, the stronger power
            if (frames > s_st[i].frames) { s_st[i].frames = frames; s_st[i].total = frames; }
            if (type == ST_SLOW ? power < s_st[i].power : power > s_st[i].power) s_st[i].power = power;
            return;
        }
    if (s_n >= 256) return;
    s_st[s_n++] = {type, tid, src ? InstId(src) : -1, frames, frames, power};
    DLog("STATUS: %s on %d for %d frames (power %.2f)", kName[type], tid, frames, power);
}
bool StatusHas(void* target, int type) {
    if (!target) return false;
    int tid = InstId(target);
    for (int i = 0; i < s_n; i++) if (s_st[i].type == type && s_st[i].target == tid) return true;
    return false;
}
void StatusClear(void* target, int type) {   // type -1: all
    int tid = target ? InstId(target) : -1;
    for (int i = 0; i < s_n; i++) if (s_st[i].target == tid && (type < 0 || s_st[i].type == type)) s_st[i].frames = 1;
}
// debuffs only (for "cleanse")
void StatusCleanse(void* target) {
    int tid = target ? InstId(target) : -1;
    for (int i = 0; i < s_n; i++)
        if (s_st[i].target == tid && (s_st[i].type == ST_BIND || s_st[i].type == ST_PARALYZE || s_st[i].type == ST_CURSE ||
                                      s_st[i].type == ST_EROSION || s_st[i].type == ST_TIMESTOP || s_st[i].type == ST_SLOW ||
                                      s_st[i].type == ST_NOHEAL || s_st[i].type == ST_RESTRICT)) s_st[i].frames = 1;
}
// damage-taken multiplier for target (Damage hook)
double StatusDamageMul(void* target) {
    if (!target) return 1;
    double m = 1; int tid = InstId(target);
    for (int i = 0; i < s_n; i++) {
        if (s_st[i].target != tid) continue;
        switch (s_st[i].type) {
        case ST_EROSION: m *= 1.25; break;
        case ST_TRANSFORM: m *= 0.8; break;
        case ST_DEVILWINGS: m *= 0.7; break;
        case ST_ANGELWINGS: m *= 0.8; break;
        }
    }
    return m;
}
double StatusPower(void* target, int type) {
    if (!target) return 0;
    int tid = InstId(target);
    for (int i = 0; i < s_n; i++) if (s_st[i].type == type && s_st[i].target == tid) return s_st[i].power;
    return 0;
}
double StatusHealMul(void* target) { return StatusHas(target, ST_NOHEAL) ? 0 : StatusHas(target, ST_CURSE) ? 0.5 : 1; }

static void SetTime(void* inst, double v) {
    RValue* r = InstVar(inst, V_TIMEFACTOR);
    if (r) { r->kind = VALUE_REAL; r->real = v; }
}
// once per frame (player Step)
void StatusTick() {
    // time factors: recompute per target
    int j = 0;
    for (int i = 0; i < s_n; i++) {
        St& s = s_st[i];
        void* t = WorldInst(s.target);
        if (!t || WorldReal(t, 861, 0) <= 0) {   // target gone or dead (other floor, killed): drop
            if (t && s.type == ST_CURSE) { void* pl = PlayerInst(); if (pl && s.src == InstId(pl)) { extern void KitOnCursedDeath(void*); KitOnCursedDeath(t); } }
            continue;
        }
        s.frames--;
        int age = s.total - s.frames;
        void* src = s.src >= 0 ? WorldInst(s.src) : nullptr;
        if (age % 60 == 0) {
            if (s.type == ST_CURSE && src) DealDamage(src, t, s.power, 0);
            if (s.type == ST_BIND && src && s.power > 0 && age > 0) DealDamage(src, t, s.power, 0);   // Magic Ribbon
            if (s.type == ST_BLESS || s.type == ST_PAINLESS) DealHeal(src ? src : t, t, WorldReal(t, V_HEALTHMAX, 10) * s.power);
            if (s.type == ST_TRANSFORM) {   // energy regeneration
                RValue* e = InstVar(t, V_ENERGY); double em = WorldReal(t, V_ENERGYMAX, 0);
                if (e && (e->kind & 0xFFFFFF) == VALUE_REAL && em > 0) e->real = e->real + em * s.power > em ? em : e->real + em * s.power;
            }
        }
        if (s.frames <= 0) {
            if (TimeOf(s.type, s.power) >= 0) {   // ending a time effect: back to normal unless another time status stays
                bool other = false;
                for (int k = 0; k < s_n; k++) if (k != i && s_st[k].target == s.target && s_st[k].frames > 0 && TimeOf(s_st[k].type, s_st[k].power) >= 0) other = true;
                if (!other) SetTime(t, 1.0);
            }
            DLog("STATUS: %s on %d ended", kName[s.type], s.target);
            continue;
        }
        s_st[j++] = s;
    }
    s_n = j;
    { extern void BuffUiSync(); BuffUiSync(); }   // mirror the player's statuses into the HUD buff row
    // apply the strongest time effect per target every frame (the game may reset the factor)
    for (int i = 0; i < s_n; i++) {
        double tv = TimeOf(s_st[i].type, s_st[i].power);
        if (tv < 0) continue;
        // slowest slowing effect wins; a speed-up only applies when nothing slows
        double slow = 2, fast = -1;
        for (int k = 0; k < s_n; k++) if (s_st[k].target == s_st[i].target) {
            double o = TimeOf(s_st[k].type, s_st[k].power);
            if (o < 0) continue;
            if (o <= 1) { if (o < slow) slow = o; } else if (o > fast) fast = o;
        }
        double best = slow <= 1 ? slow : fast;
        void* t = WorldInst(s_st[i].target);
        if (t) SetTime(t, best);
    }
}
// for drawing: statuses of one character (types + remaining fraction)
int StatusList(void* target, int* types, float* frac, int max) {
    int n = 0, tid = target ? InstId(target) : -1;
    for (int i = 0; i < s_n && n < max; i++)
        if (s_st[i].target == tid) { types[n] = s_st[i].type; frac[n] = s_st[i].frames / (float)s_st[i].total; n++; }
    return n;
}
int StatusListFrames(void* target, int* types, int* frames, int* total, int max) {
    int n = 0, tid = target ? InstId(target) : -1;
    for (int i = 0; i < s_n && n < max; i++)
        if (s_st[i].target == tid) { types[n] = s_st[i].type; frames[n] = s_st[i].frames; total[n] = s_st[i].total; n++; }
    return n;
}
bool StatusAny() { return s_n > 0; }
void StatusResetAll() {
    for (int i = 0; i < s_n; i++) if (TimeOf(s_st[i].type, s_st[i].power) >= 0) { void* t = WorldInst(s_st[i].target); if (t) SetTime(t, 1.0); }
    s_n = 0;
}
void StatusLogAll() {
    Log("AT: %d statuses", s_n);
    for (int i = 0; i < s_n; i++) Log("AT: status %s on %d, %d/%d frames, power %.2f", kName[s_st[i].type], s_st[i].target, s_st[i].frames, s_st[i].total, s_st[i].power);
}
