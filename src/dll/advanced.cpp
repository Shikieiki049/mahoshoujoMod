// DredMod v4: the second-tier kits and what they change elsewhere.
//  - Exceed Mode (Nanoha, class 114): Excellion Buster (active 336), Exceed Jacket (passive 337), Blaster System (toggle 338)
//  - Sonic Form (Fate, class 119): Riot Zamber (active 339), Sonic Jacket (passive 340), Sonic Drive (toggle 341)
//  - Corroding Fangs (Half-Witch 320): a toggle stance cycling STR -> DEX -> SPD -> off (+3 / +5 to that stat,
//    hits may erode), through hooks on GetSTR / GetDEX / GetSPD
//  - Film of Memories (Homulilly 332, passive): every 3rd (2nd) damaging spell is replayed (mgspells.cpp)
//  - owning an advanced class strengthens its branch's base spells (extra casts, hits, shorter cooldowns)
//  - ability descriptions follow all of this (and the witch / half-witch forms) at run time
#include "gml.h"
#include "MinHook.h"
#include "status.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <map>

RValue* InstVar(void* inst, int slot);
int InstId(void* inst);
void* PlayerInst();
int PlayerClassSlotRank(int id, int slot);
bool PlayerOwnsClass(int id);
bool ModClassActive(int id);
int MagicForm();
const char* ModText(const char* key, const char* fallback);
void DealDamage(void* attacker, void* target, double amount, int type);
float PosX(void* inst); float PosY(void* inst);
void FxBeam(float x0, float y0, float x1, float y1, float width, int dur, int col, int delay);
void FxSparks(float x, float y, int n, float speed, int dur, int col, int delay, float grav);
void FxCast(int ab, int form, int rank);
void FxCircleAt(int fam, float x, float y, float scale, int dur, int col, bool top, int delay);
int FxFamilyOf(const char* n);

enum { C_NANOHA = 112, C_FATE = 109, C_HOMULILLY = 118, C_HALFWITCH = 111, C_EXCEED = 114, C_SONIC = 119,
       C_SAYAKA = 132, C_OKTAVIA = 133, C_ENVOYSAYAKA = 134 };
enum { V_HEALTH = 861, V_HEALTHMAX = 862, V_ENERGY = 698, V_ENERGYMAX = 705, V_TIMEFACTOR = 1210 };

static int s_fang;            // 0 off, 1 STR, 2 DEX, 3 SPD
static bool s_blaster, s_drive;

static int MaxRank(int cls) { int m = 0; for (int s = 0; s < 3; s++) { int r = PlayerClassSlotRank(cls, s); if (r > m) m = r; } return m; }
bool AdvExceed() { return ModClassActive(C_EXCEED) && PlayerOwnsClass(C_EXCEED); }
bool AdvSonic() { return ModClassActive(C_SONIC) && PlayerOwnsClass(C_SONIC); }
bool AdvOktavia() { return ModClassActive(C_OKTAVIA) && PlayerOwnsClass(C_OKTAVIA); }
bool AdvEnvoySayaka() { return ModClassActive(C_ENVOYSAYAKA) && PlayerOwnsClass(C_ENVOYSAYAKA); }
int AdvExceedPassive() { return ModClassActive(C_EXCEED) ? PlayerClassSlotRank(C_EXCEED, 1) : 0; }
int AdvSonicPassive() { return ModClassActive(C_SONIC) ? PlayerClassSlotRank(C_SONIC, 1) : 0; }
bool AdvBlaster() { return s_blaster && PlayerClassSlotRank(C_EXCEED, 2) > 0; }
bool AdvDrive() { return s_drive && PlayerClassSlotRank(C_SONIC, 2) > 0; }
int AdvFangRank() { return ModClassActive(C_HALFWITCH) ? PlayerClassSlotRank(C_HALFWITCH, 2) : 0; }
int AdvFang() { return AdvFangRank() > 0 ? s_fang : 0; }
int AdvFilmRank() { return ModClassActive(C_HOMULILLY) ? PlayerClassSlotRank(C_HOMULILLY, 2) : 0; }
void AdvReset() { s_fang = 0; s_blaster = s_drive = false; extern void KitReset(); KitReset(); extern void WpnReset(); WpnReset(); }
void AdvSave(const char* ini) { char b[32]; snprintf(b, sizeof b, "%d %d %d", s_fang, s_blaster ? 1 : 0, s_drive ? 1 : 0); WritePrivateProfileStringA("Advanced", "State", b, ini); extern void KitSave(const char*); KitSave(ini); extern void WpnSave(const char*); WpnSave(ini); }
void AdvLoad(const char* ini) { char b[32] = "0 0 0"; GetPrivateProfileStringA("Advanced", "State", "0 0 0", b, sizeof b, ini); int f = 0, bl = 0, d = 0; sscanf(b, "%d %d %d", &f, &bl, &d); s_fang = f & 3; s_blaster = bl != 0; s_drive = d != 0; extern void KitLoad(const char*); KitLoad(ini); extern void WpnLoad(const char*); WpnLoad(ini); }

// ---- toggles (Incantation_Blank -> MagicToggle -> here); true = handled ----
bool AdvToggle(int ab) {
    void* p = PlayerInst();
    if (!p) return false;
    float x = PosX(p), y = PosY(p);
    switch (ab) {
    case 342: { extern bool GirlDressUp(); SfxPlay("dressup", 0.7); return GirlDressUp(); }
    case 343: { extern bool GirlGearToggle(); return GirlGearToggle(); }
    case 320: {
        s_fang = (s_fang + 1) % 4;
        SfxPlay(s_fang ? "fangs" : "toggle_off", 0.8, s_fang ? 0.9 + 0.1 * s_fang : 1);
        static const int col[4] = {0xFFFFFF, 0x3C50FF, 0x50FF8C, 0xFFD250};   // STR red, DEX green, SPD blue (BGR)
        FxCast(320, MagicForm(), 1);
        FxSparks(x, y - 8, s_fang ? 14 : 6, 2.2f, 22, col[s_fang], 0, 0.05f);
        DLog("ADV: Corroding Fangs stance %d", s_fang);
        return true;
    }
    case 338:
        s_blaster = !s_blaster;
        SfxPlay(s_blaster ? "blaster_on" : "toggle_off", 0.9);
        FxCircleAt(FxFamilyOf("nanoha"), x, y, s_blaster ? 1.1f : 0.6f, 50, s_blaster ? 0x6E50FF : 0xFFFFFF, false, 0);
        FxSparks(x, y - 8, s_blaster ? 18 : 6, 2.6f, 24, 0xC878FF, 0, 0.04f);
        DLog("ADV: Blaster System %s", s_blaster ? "on" : "off");
        return true;
    case 341:
        s_drive = !s_drive;
        SfxPlay(s_drive ? "electric_on" : "toggle_off", 0.9);
        FxCircleAt(FxFamilyOf("fate"), x, y, s_drive ? 1.0f : 0.6f, 40, 0xFFFFFF, false, 0);
        for (int k = 0; k < (s_drive ? 6 : 2); k++) FxBeam(x - 20 + k * 8.f, y - 30, x - 18 + k * 8.f, y, 2, 8, 0x46D7FF, k * 2);
        DLog("ADV: Sonic Drive %s", s_drive ? "on" : "off");
        return true;
    }
    { extern bool KitToggle(int); if (KitToggle(ab)) return true; }   // second-row toggles (kits.cpp)
    return false;
}

// ---- stat bonuses: GetSTR / GetDEX / GetSPD / GetCON / GetDEF + melee reach (GetItemStat) ----
static GmlScript o_GetSTR, o_GetDEX, o_GetSPD, o_GetCON, o_GetDEF, o_GetItemStat;
static double Real(void* p, int s, double d) { RValue* v = p ? InstVar(p, s) : nullptr; return v && (v->kind & 0xFFFFFF) == VALUE_REAL ? v->real : d; }
static int FangBonus() { int r = AdvFangRank(); return r >= 2 ? 5 : 3; }
int SayakaTempoStatBonus(void* p, int rankOverride = 0) {
    extern bool KitToggleOn(int); extern int KitRank(int);
    if (!p) return 0;
    int r = rankOverride > 0 ? rankOverride : (KitToggleOn(389) ? KitRank(389) : 0);
    if (r <= 0) return 0;
    double eng = Real(p, 710, 0), in = Real(p, 944, 0);
    int b = (int)((r >= 2 ? 0.25 : 0.15) * eng + (r >= 2 ? 0.15 : 0.10) * in);
    int mn = r >= 2 ? 3 : 2;
    return b < mn ? mn : b;
}
static bool ForPlayer(void* self, int argc, RValue** args) {
    void* p = PlayerInst(); if (!p) return false;
    if (argc >= 1 && (args[0]->kind & 0xFFFFFF) == VALUE_REAL) return (int)args[0]->real == InstId(p);
    return self == p;
}
static RValue* AddStat(GmlScript o, int stance, double extra, void* self, void* other, RValue* res, int argc, RValue** args) {
    RValue* r = o(self, other, res, argc, args);
    if (r && (r->kind & 0xFFFFFF) == VALUE_REAL && ForPlayer(self, argc, args)) {
        double add = (stance > 0 && AdvFang() == stance ? FangBonus() : 0) + extra;
        if (add) r->real += add;
    }
    return r;
}
static RValue* __cdecl h_GetSTR(void* s, void* o, RValue* r, int c, RValue** a) { extern double SpireRelicStatBonus(void*, int); void* p = PlayerInst(); return AddStat(o_GetSTR, 1, SayakaTempoStatBonus(p) + SpireRelicStatBonus(p, 0), s, o, r, c, a); }
static RValue* __cdecl h_GetDEX(void* s, void* o, RValue* r, int c, RValue** a) { return AddStat(o_GetDEX, 2, 0, s, o, r, c, a); }
static RValue* __cdecl h_GetCON(void* s, void* o, RValue* r, int c, RValue** a) { extern double SpireRelicStatBonus(void*, int); void* p = PlayerInst(); return AddStat(o_GetCON, 0, SayakaTempoStatBonus(p) + SpireRelicStatBonus(p, 3), s, o, r, c, a); }
static RValue* __cdecl h_GetDEF(void* s, void* o, RValue* r, int c, RValue** a) {
    extern double SpireRelicStatBonus(void*, int);
    void* p = PlayerInst();
    return AddStat(o_GetDEF, 0, SayakaTempoStatBonus(p) + SpireRelicStatBonus(p, 1) + (p && StatusHas(p, ST_PAINLESS) ? 3 : 0), s, o, r, c, a);
}
static RValue* __cdecl h_GetItemStat(void* s, void* o, RValue* r, int c, RValue** a) {
    RValue* out = o_GetItemStat(s, o, r, c, a);
    if (!out || (out->kind & 0xFFFFFF) != VALUE_REAL || c < 2 || (a[1]->kind & 0xFFFFFF) != VALUE_REAL || (int)a[1]->real != 113) return out;
    void* p = PlayerInst(); if (!p) return out;
    extern bool KitToggleOn(int); extern int KitRank(int); extern void* FindInstance(int);
    extern double SpireRelicReachBonus(void*);
    double extraReach = (KitToggleOn(389) ? (KitRank(389) >= 2 ? 10.0 : 6.0) : 0.0) + SpireRelicReachBonus(p);
    if (extraReach <= 0) return out;
    int pid = InstId(p); bool mine = false;
    if (s) { RValue* fl = InstVar(s, 778); if (fl && (fl->kind & 0xFFFFFF) == VALUE_REAL && (int)fl->real == pid) mine = true; }
    if (!mine && (a[0]->kind & 0xFFFFFF) == VALUE_REAL && a[0]->real >= 100000) {
        void* it = FindInstance((int)a[0]->real);
        if (it && (int)Real(it, 1180, -1) == pid) mine = true;
    }
    if (mine && out->real > 0) out->real += extraReach;
    return out;
}
// Vanilla bug: Wield_Book announces a miscast with CreateAnouncement(GetString("gui", "miscast")), so the announcement
// looks up the already translated text as a key and shows "[announce:Miscast{0 args}]". A missing [announce] key
// now shows the text itself.
static GmlScript o_GetString;
static RValue* __cdecl h_GetString(void* s, void* o, RValue* r, int c, RValue** a) {
    RValue* res = o_GetString(s, o, r, c, a);
    if (res && (res->kind & 0xFFFFFF) == VALUE_STRING && res->str && res->str->str) {
        const char* t = res->str->str; size_t n = strlen(t);
        if (n > 17 && !strncmp(t, "[announce:", 10) && !strcmp(t + n - 7, " args}]")) {   // "[announce:<text>{N args}]"
            std::string inner(t + 10, n - 10); size_t b = inner.rfind('{');
            if (b != std::string::npos && b > 0) {
                inner.resize(b);
                static int logged; if (logged++ < 3) Log("ADV: announce key '%s' missing -> shown as text", inner.c_str());
                SetStr(res, inner.c_str());
            }
        }
    }
    return res;
}
static RValue* __cdecl h_GetSPD(void* s, void* o, RValue* r, int c, RValue** a) {
    extern double SpireRelicStatBonus(void*, int);
    void* p = PlayerInst();
    double ex = (AdvSonicPassive() > 0 ? 2 : 0) + SayakaTempoStatBonus(p) + SpireRelicStatBonus(p, 2) + (p && StatusHas(p, ST_PAINLESS) ? 3 : 0);
    return AddStat(o_GetSPD, 3, ex, s, o, r, c, a);
}

// ---- damage: attackerIsPlayer / targetIsPlayer, spell = a spell source, dot = damage over time ----
double AdvDamageMul(bool byPlayer, bool toPlayer, bool spell, bool dot) {
    double m = 1;
    if (toPlayer) {
        if (int r = AdvExceedPassive()) m *= r >= 2 ? 0.8 : 0.85;
        if (AdvSonicPassive() > 0) m *= 1.35;
    }
    if (byPlayer && !dot) {
        void* p = PlayerInst();
        if (p && StatusHas(p, ST_PAINLESS)) m *= 1.25;
    }
    if (byPlayer && spell) {
        if (int r = AdvExceedPassive()) m *= r >= 2 ? 1.3 : 1.25;
        if (AdvBlaster()) m *= 1.4;
    }
    if (byPlayer && !spell && !dot) {
        if (int r = AdvSonicPassive()) m *= r >= 2 ? 1.4 : 1.3;
    }
    return m;
}
// after a direct hit by the player on an enemy: Fangs erosion, Sonic Drive lightning
void AdvOnPlayerHit(void* target, bool spell, bool dot) {
    void* p = PlayerInst(); if (!p || !target || dot) return;
    if (int f = AdvFang()) { (void)f; int r = AdvFangRank(); if (rand() % 100 < (r >= 2 ? 35 : 20)) StatusApply(ST_EROSION, target, p, 180, 0); }
    if (!spell && AdvOktavia() && StatusHas(p, ST_PAINLESS)) {
        extern void DealHeal(void*, void*, double);
        DealHeal(p, p, Real(p, V_HEALTHMAX, 30) * 0.03);
    }
    static int guard; if (guard) return;
    if (!spell && AdvDrive()) {
        static unsigned last; unsigned now = GetTickCount(); if (now - last < 150) return; last = now;
        extern int g_curCastAb; int o = g_curCastAb; g_curCastAb = 341;
        double in = 5; { RValue* v = InstVar(p, 944); if (v && (v->kind & 0xFFFFFF) == VALUE_REAL) in = v->real; }
        guard++; DealDamage(p, target, 0.25 * in, 0); guard--;
        g_curCastAb = o;
        float x = PosX(target), y = PosY(target);
        FxBeam(x + 4, y - 60, x, y, 3, 8, 0x46D7FF, 0); FxSparks(x, y, 5, 1.8f, 12, 0x46D7FF, 0, 0.05f);
    }
}
// spells cost more under the Exceed Jacket; Blaster costs health
double AdvEnergyCostMul() { extern double WpnEnergyCostMul(); extern double SpireRelicEnergyCostMul(void*); return (AdvExceedPassive() > 0 ? 1.3 : 1) * WpnEnergyCostMul() * SpireRelicEnergyCostMul(PlayerInst()); }
void AdvOnSpellCast(void* p) {
    if (!p || !AdvBlaster()) return;
    RValue* h = InstVar(p, V_HEALTH); RValue* hm = InstVar(p, V_HEALTHMAX);
    if (h && hm && (h->kind & 0xFFFFFF) == VALUE_REAL && (hm->kind & 0xFFFFFF) == VALUE_REAL) {
        double c = hm->real * 0.04; if (h->real - c < 1) c = h->real - 1; if (c > 0) h->real -= c;
    }
}
// base spells strengthened by an advanced class
int AdvExtraCasts(int ab) {
    if (ab == 194 && AdvExceed()) return 1;   // Divine Shooter: one more volley
    if (ab == 312 && AdvSonic()) return 1;    // Photon Lancer: one more bolt
    return 0;
}
int AdvExtraCastsAll(int ab) { extern int WpnExtraCasts(int); return AdvExtraCasts(ab) + WpnExtraCasts(ab);
}
int AdvBeamHitsMul(int ab) { return ab == 195 && AdvExceed() ? 2 : 1; }   // Divine Buster: double the hits
// cooldowns: 85% of the table, then shorter with INT: / (1 + 1.5% per INT point), never below 40%
static double IntCooldownMul() {
    void* p = PlayerInst(); if (!p) return 1;
    RValue* v = InstVar(p, 944); double in = v && (v->kind & 0xFFFFFF) == VALUE_REAL ? v->real : 0;
    double m = 0.85 / (1 + 0.015 * (in > 0 ? in : 0));
    return m < 0.4 ? 0.4 : m;
}
double AdvCooldownMul(int ab) { extern double KitCooldownMul(int); extern double WpnCooldownMul(int); return (ab == 313 && AdvSonic() ? 0.5 : 1) * KitCooldownMul(ab) * WpnCooldownMul(ab) * IntCooldownMul(); }   // Sonic Move
int AdvThunderExtra() { return AdvSonic() ? 3 : 0; }

// ---- every player step: speed (Sonic), Sonic Drive drain ----
double g_playerSpeedMul = 1;   // movement / action speed of the player (Axel Fin, Sonic, Flash...)
static bool KitToggleOnX(int ab) { extern bool KitToggleOn(int); return KitToggleOn(ab); }
static GmlScript o_GetSpeed;
static RValue* __cdecl h_GetSpeed(void* self, void* other, RValue* r, int c, RValue** a) {
    RValue* x = o_GetSpeed(self, other, r, c, a);
    if (x && g_playerSpeedMul != 1 && (x->kind & 0xFFFFFF) == VALUE_REAL && self && self == PlayerInst()) {
        static int n; if (++n % 300 == 1) DLog("ADV: player speed %.2f x %.2f", x->real, g_playerSpeedMul);
        x->real *= g_playerSpeedMul; }
    return x;
}
void AdvSpeedInit() {
    void* t = FindScript("gml_Script_GetSpeed");
    bool ok = t && MH_CreateHook(t, (void*)h_GetSpeed, (void**)&o_GetSpeed) == MH_OK && MH_EnableHook(t) == MH_OK;
    Log("ADV: speed hook %s", ok ? "ok" : "FAILED");
}
void AdvTick(void* p) {
    if (!p) return;
    extern void KitTick(void*); extern double KitSpeedMul(); extern double SpireRelicSpeedMul(void*); KitTick(p);
    double f = KitSpeedMul() * SpireRelicSpeedMul(p);
    if (AdvSonicPassive() > 0) f *= 1.15;
    if (AdvDrive()) {
        f *= 1.35;
        static int t; if (++t % 60 == 0) {   // 1% energy per second, off when empty
            RValue* e = InstVar(p, V_ENERGY); double em = Real(p, V_ENERGYMAX, 0);
            if (e && (e->kind & 0xFFFFFF) == VALUE_REAL) { e->real -= em * 0.01; if (e->real <= 0) { e->real = 0; s_drive = false; DLog("ADV: Sonic Drive out of energy"); } }
        }
    }
    // Axel Fin / Pain Suppression: immune to slowing (the game's own Slow, and ours)
    bool noSlow = KitToggleOnX(344) || StatusHas(p, ST_PAINLESS);
    if (noSlow) { RValue* sl = InstVar(p, 1422); if (sl && (sl->kind & 0xFFFFFF) == VALUE_REAL && sl->real > 0) sl->real = 0; }
    bool slowed = (StatusHas(p, ST_BIND) && !StatusHas(p, ST_PAINLESS)) || StatusHas(p, ST_PARALYZE) || StatusHas(p, ST_TIMESTOP) || (StatusHas(p, ST_SLOW) && !noSlow);
    // the game rewrites PersonalTimeFactor every frame: the factor is applied in GetSpeed (h_GetSpeed) instead
    g_playerSpeedMul = slowed ? 1 : f * (StatusHas(p, ST_SONIC) ? 1.35 : 1);
}

// ---- dynamic descriptions: base text (after translation) + lines for what is active now ----
static std::map<int, std::string> s_base;   // field 2 as translated
static std::string s_lastKey;
void AdvDescReset() { s_base.clear(); s_lastKey.clear(); }
static void Line(std::string& d, const char* key, const char* en) { d += "#"; d += ModText(key, en); }
void AdvDescTick() {
    void* p = PlayerInst(); if (!p) return;
    int form = MagicForm();
    bool ex = AdvExceed(), so = AdvSonic(), okv = AdvOktavia(), env = AdvEnvoySayaka();
    extern double MagicSpellPowerMul(void*); extern int KitRank(int); extern bool KitToggleOn(int);
    double eng = Real(p, 710, 0), in = Real(p, 944, 0), spm = MagicSpellPowerMul(p);
    int r389 = KitRank(389); bool on389 = KitToggleOn(389);
    char key[128]; snprintf(key, sizeof key, "%d%d%d%d%d%d%d%d%d%d_%d%d_%.0f_%.0f_%.2f", form, ex, so, okv, env, AdvExceedPassive(), AdvSonicPassive(), AdvBlaster(), AdvDrive(), AdvFang(), r389, on389, eng, in, spm);
    static int frame; if (++frame % 30 && s_lastKey == key) return;   // re-checked twice a second (translations may reset the rows)
    static const int ids[] = {194, 195, 196, 304, 306, 308, 310, 312, 313, 314, 317, 320, 322, 329, 331, 380, 381, 382, 389};
    s_lastKey = key;
    for (int id : ids) {
        const char* cur = GGetStr(20, 2, id);
        if (!cur) continue;
        auto it = s_base.find(id);
        if (it == s_base.end() || strncmp(cur, it->second.c_str(), it->second.size()) != 0) { s_base[id] = cur; it = s_base.find(id); }
        std::string d = it->second;
        switch (id) {
        case 304: { char b[192]; snprintf(b, sizeof b, "#当前法术/专属武器倍率: x%.2f#公式: (1 + 4%%×ENG + 1%%×INT) × 共鸣/污浊#(当前 ENG %.0f, INT %.0f)", spm, eng, in); d += b; break; }
        case 389: { int rk = r389 >= 2 ? 2 : 1, sb = SayakaTempoStatBonus(p, rk), rb = rk >= 2 ? 10 : 6;
                    char b[192]; snprintf(b, sizeof b, "#当前换算 (%d级%s): STR/DEF/SPD/CON 各 +%d, 近战范围 +%d", rk, on389 ? " 已开启" : "", sb, rb); d += b; break; }
        case 380: if (okv) Line(d, "adv_okt_380", "[Mermaid Witch] Wider arc + 80% INT abyssal finisher.");
                  else if (env) Line(d, "adv_env_380", "[Envoy] Wider arc + 80% INT sacred tidal finisher."); break;
        case 381: if (okv) Line(d, "adv_okt_381", "[Mermaid Witch] +2 orbiting blades, blades slow 2 s.");
                  else if (env) Line(d, "adv_env_381", "[Envoy] +2 orbiting blades, blades purify 0.5% corruption."); break;
        case 382: if (okv) Line(d, "adv_okt_382", "[Mermaid Witch] Lasts 10 s, melee hits steal 3% HP.");
                  else if (env) Line(d, "adv_env_382", "[Envoy] Lasts 10 s, no corruption cost."); break;
        case 194: if (ex) Line(d, "adv_exceed_194", "[Exceed] One more volley of spheres."); break;
        case 195: if (ex) Line(d, "adv_exceed_195", "[Exceed] Twice the hits."); break;
        case 196: if (ex) Line(d, "adv_exceed_196", "[Exceed] Beam 30% wider, 16 hits."); break;
        case 312: if (so) Line(d, "adv_sonic_312", "[Sonic] One more bolt."); break;
        case 313: if (so) Line(d, "adv_sonic_313", "[Sonic] Cooldown halved."); break;
        case 314: if (so) Line(d, "adv_sonic_314", "[Sonic] +3 strikes."); break;
        case 320: { static const char* k[4] = {"adv_fang_0", "adv_fang_1", "adv_fang_2", "adv_fang_3"};
                    static const char* e[4] = {"Stance: off.", "Stance: Strength.", "Stance: Dexterity.", "Stance: Speed."};
                    Line(d, k[AdvFang()], e[AdvFang()]); break; }
        }
        if (form == 1) switch (id) {
            case 195: Line(d, "adv_witch_195", "[Witch] Three dark beams in a fan, x2 hits."); break;
            case 306: Line(d, "adv_witch_306", "[Witch] +2 volleys."); break;
            case 196: case 308: case 310: case 314: case 317: case 322: case 329: case 331: Line(d, "adv_witch_dmg", "[Witch] Damage x1.5, 1 HP per hit."); break;
        } else if (form == 2) switch (id) {
            case 195: Line(d, "adv_half_195", "[Half-Witch] Beam 20% stronger."); break;
            case 306: Line(d, "adv_half_306", "[Half-Witch] +1 volley."); break;
            case 196: case 308: case 310: case 314: case 317: case 322: case 329: case 331: Line(d, "adv_half_dmg", "[Half-Witch] Damage x1.2."); break;
        }
        if (strcmp(d.c_str(), cur) != 0) GSetStr(20, 2, id, d.c_str());
    }
}

void AdvInit() {
    struct { const char* n; void* h; GmlScript* o; } hk[] = {
        {"gml_Script_GetSTR", (void*)h_GetSTR, &o_GetSTR}, {"gml_Script_GetDEX", (void*)h_GetDEX, &o_GetDEX}, {"gml_Script_GetSPD", (void*)h_GetSPD, &o_GetSPD},
        {"gml_Script_GetCON", (void*)h_GetCON, &o_GetCON}, {"gml_Script_GetDEF", (void*)h_GetDEF, &o_GetDEF}, {"gml_Script_GetItemStat", (void*)h_GetItemStat, &o_GetItemStat},
        {"gml_Script_GetString", (void*)h_GetString, &o_GetString}};
    int ok = 0;
    for (auto& h : hk) { void* t = FindScript(h.n); if (t && MH_CreateHook(t, h.h, (void**)h.o) == MH_OK && MH_EnableHook(t) == MH_OK) ok++; else *h.o = nullptr; }
    Log("ADV: %d/7 stat/item/string hooks", ok);
    AdvSpeedInit();
    extern void GirlInit(); GirlInit();
}
