// DredMod: magical-girl systems that live outside single spells.
//  - Corruption gauge: spending mana raises it, killing enemies lowers it, Law of Cycles purifies it. Its size
//    grows with the girl: Max = MaxBase + MaxPerCON*CON + MaxPerENG*ENG + MaxPerINT*INT (about 100 at level 1).
//    Purification and the thresholds are fractions of Max, so a sturdier girl just takes longer to fall.
//  - Transformation: Witch / Half-Witch are toggled forms (abilities 315 / 318). Half-Witch needs the gauge
//    at HalfWitchMin or more. A Witch whose gauge fills becomes a permanent witch: the race is kept, the
//    growth gets worse, healing received is reduced and the form can no longer be undone.
//  - In the normal form a clouded gauge weakens the girl (Clouded / Despairing, shown as HUD buffs).
//  - ENG-based spell power: hits from magical-girl spells are scaled by ENG (strong) and INT (weak).
//  - The gauge is drawn on the HUD and saved next to the game's own save (saves\<slot>\dredmod.ini).
// Every value comes from DredMod\config.ini; all hooks fall back to vanilla behaviour on failure.
#include "gml.h"
#include "MinHook.h"
#include <windows.h>
#include <string>
#include <stdio.h>
#include <stdlib.h>

extern std::string g_modDir;
void* PlayerInst();
RValue* InstVar(void* inst, int slot);
int InstId(void* inst);
bool GmlDrawAvailable(); double GuiWidth(); double GuiHeight();
void DrawAlpha(double a); void DrawRect(double, double, double, double, int, bool); void DrawText(double, double, const char*, double, int, double);
void DrawAlign(int h, int v);
extern int g_dbgForceClass;

enum { V_ENERGY = 698, V_ENERGYMAX = 705, V_HEALTH = 861, V_HEALTHMAX = 862, V_CON = 540, V_ENG = 710, V_INT = 944, V_CLASS = 485 };
enum { FORM_NONE = 0, FORM_WITCH = 1, FORM_HALF = 2 };

// ---- config ----
static double c_gainPerEnergy = 0.5, c_killPurify = 1.5, c_lawPurify = 40, c_halfMin = 50, c_engDmg = 0.04, c_intDmg = 0.01;
static double c_permHealMul = 0.5, c_killPurifySec = 4, c_staffEnergy = 1, c_staffUnpaid = 0.5;
// the curse gauge of a permanent witch: kills feed it, spending energy drains it, full = next curse level
static double c_curseKill = 4, c_curseKillSec = 12, c_curseSpend = 0.3, c_curseBase = 100, c_curseStep = 40, c_curseDmg = 0.03;
static int c_curseSkillPts = 1, c_curseAttrPts = 1, c_curseMaxLevel = 30;
static double c_maxBase = 40, c_maxCon = 2, c_maxEng = 4, c_maxInt = 2;   // gauge size
static double c_tier1 = 60, c_tier2 = 85, c_tier1Spell = 0.9, c_tier2Spell = 0.75, c_tier2Taken = 1.15;   // normal-form penalty
static double Cfg(const std::string& ini, const char* s, const char* k, const char* def, double lo, double hi) {
    char b[32]; GetPrivateProfileStringA(s, k, def, b, sizeof b, ini.c_str());
    double v = atof(b);
    return (v >= lo && v <= hi) ? v : atof(def);
}
void LoadMagicConfig() {
    std::string ini = g_modDir + "config.ini";
    c_gainPerEnergy = Cfg(ini, "Corruption", "GainPerEnergy", "0.5", 0, 10);
    c_killPurify = Cfg(ini, "Corruption", "KillPurify", "1.5", 0, 100);
    c_killPurifySec = Cfg(ini, "Corruption", "KillPurifyPerSecond", "4", 0, 100);
    c_staffEnergy = Cfg(ini, "Corruption", "StaffEnergy", "1", 0, 10);
    c_staffUnpaid = Cfg(ini, "Corruption", "StaffUnpaid", "0.5", 0, 10);
    c_lawPurify = Cfg(ini, "Corruption", "LawOfCyclesPurify", "40", 0, 100);
    c_halfMin = Cfg(ini, "Corruption", "HalfWitchMin", "50", 0, 100);
    c_permHealMul = Cfg(ini, "Corruption", "PermanentWitchHealing", "0.5", 0, 1);
    c_tier1 = Cfg(ini, "Corruption", "Clouded", "60", 1, 100);
    c_tier2 = Cfg(ini, "Corruption", "Despairing", "85", 1, 100);
    c_tier1Spell = Cfg(ini, "Corruption", "CloudedSpellPower", "0.9", 0.1, 1);
    c_tier2Spell = Cfg(ini, "Corruption", "DespairingSpellPower", "0.75", 0.1, 1);
    c_tier2Taken = Cfg(ini, "Corruption", "DespairingDamageTaken", "1.15", 1, 3);
    c_maxBase = Cfg(ini, "Corruption", "MaxBase", "40", 1, 10000);
    c_maxCon = Cfg(ini, "Corruption", "MaxPerCON", "2", 0, 100);
    c_maxEng = Cfg(ini, "Corruption", "MaxPerENG", "4", 0, 100);
    c_maxInt = Cfg(ini, "Corruption", "MaxPerINT", "2", 0, 100);
    c_curseKill = Cfg(ini, "Curse", "PerKill", "4", 0, 1000);
    c_curseKillSec = Cfg(ini, "Curse", "KillsPerSecondCap", "12", 0, 1000);
    c_curseSpend = Cfg(ini, "Curse", "LossPerEnergy", "0.3", 0, 100);
    c_curseBase = Cfg(ini, "Curse", "FirstLevel", "100", 1, 100000);
    c_curseStep = Cfg(ini, "Curse", "MorePerLevel", "40", 0, 100000);
    c_curseDmg = Cfg(ini, "Curse", "DamagePerLevel", "0.03", 0, 1);
    c_curseSkillPts = (int)Cfg(ini, "Curse", "SkillPointsPerLevel", "1", 0, 10);
    c_curseAttrPts = (int)Cfg(ini, "Curse", "AttributePointsPerLevel", "1", 0, 10);
    c_curseMaxLevel = (int)Cfg(ini, "Curse", "MaxLevel", "30", 1, 999);
    c_engDmg = Cfg(ini, "MagicalGirl", "DamagePerENG", "0.04", 0, 1);
    c_intDmg = Cfg(ini, "MagicalGirl", "DamagePerINT", "0.01", 0, 1);
}

// ---- state (per run, saved with the game) ----
static double s_corr;       // points, 0..CorrMax()
static int s_form;          // FORM_*
static int s_permanent;     // 1 = permanent witch
static int s_kills;         // debug counter
static double s_curse;      // permanent witch: curse points, 0..CurseMax()
static int s_curseLv;       // curse level reached
static int s_curseFlash;    // frames of HUD flash after a curse level
static int s_flash;         // frames of HUD flash after a change of form

int g_dbgOwnWitch;   // autotest "ownwitch 1": treat the Witch class as learned
extern int WitchClassId();
static bool HasClass(void* p, int cls) {
    if (g_dbgOwnWitch && cls == WitchClassId()) return true;
    RValue* v = p ? InstVar(p, V_CLASS) : nullptr;
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) return false;
    for (int r = 0; r < v->arr->numRows; r++) {
        ArrayRow* row = &v->arr->rows[r];
        if (row->length > 0 && (row->arr[0].kind & 0xFFFFFF) == VALUE_REAL && (int)row->arr[0].real == cls) return true;
    }
    return false;
}
extern int WitchClassId(), HalfWitchClassId(), NanohaClassId();
// rank of the active form ability (Witchification / Half-Witchification, slot 0 of its class): 0 when no form
int MagicFormRank();
static double Real(void* p, int slot, double def = 0) {
    RValue* v = p ? InstVar(p, slot) : nullptr;
    return (v && (v->kind & 0xFFFFFF) == VALUE_REAL) ? v->real : def;
}
// gauge size from the player's current stats (equipment included); cached so a level-up shows at once
static double s_max = 100;
static double CorrMax() {
    void* p = PlayerInst();
    if (p) {
        double m = c_maxBase + c_maxCon * Real(p, V_CON) + c_maxEng * Real(p, V_ENG) + c_maxInt * Real(p, V_INT);
        if (m >= 10 && m < 100000) s_max = m;
    }
    return s_max;
}
static double Pct() { return s_corr * 100.0 / CorrMax(); }   // 0..100
static void Clamp() { double m = CorrMax(); if (s_corr < 0) s_corr = 0; if (s_corr > m) s_corr = m; }

int MagicForm() {
    if (g_dbgForceClass == 110) return FORM_WITCH;
    if (g_dbgForceClass == 111) return FORM_HALF;
    return s_form;
}
double MagicCorruption() { return Pct(); }
static double CurseMax() { return c_curseBase + c_curseStep * s_curseLv; }
int MagicCurseLevel() { return s_permanent ? s_curseLv : 0; }
// curse levels make the witch stronger: damage x (1 + DamagePerLevel x level)
double MagicCurseDamageMul() { return s_permanent ? 1 + c_curseDmg * s_curseLv : 1; }
static void AddInstReal(void* p, int slot, double d) { RValue* v = InstVar(p, slot); if (v && (v->kind & 0xFFFFFF) == VALUE_REAL) v->real += d; }
static void CurseAdd(void* p, double pts) {
    if (!s_permanent || !p) return;
    s_curse += pts; if (s_curse < 0) s_curse = 0;
    while (s_curse >= CurseMax() && s_curseLv < c_curseMaxLevel) {
        s_curse -= CurseMax(); s_curseLv++; s_curseFlash = 150;
        AddInstReal(p, 1411 /*SkillPoints*/, c_curseSkillPts);
        AddInstReal(p, 317 /*AttributePoints*/, c_curseAttrPts);
        SfxPlay("curse_level", 1.0);
        extern void FxWorld(int, float, float, float, int, int); extern float PosX(void*); extern float PosY(void*);
        FxWorld(7 /*FXW_DARKBURST*/, PosX(p), PosY(p), 1.6f, 50, 0x3C1E8C);
        extern void FxRing(float, float, float, float, int, int, int); FxRing(PosX(p), PosY(p) - 6, 6, 90, 40, 0x2828B4, 0); FxRing(PosX(p), PosY(p) - 6, 4, 60, 30, 0xAA3C8C, 6);
        DLog("MAGIC: curse level %d (+%d skill, +%d attribute points)", s_curseLv, c_curseSkillPts, c_curseAttrPts);
    }
    if (s_curseLv >= c_curseMaxLevel && s_curse > CurseMax()) s_curse = CurseMax();
}
bool MagicPermanent() { return s_permanent != 0; }
// normal form (no witch form, not a permanent witch): a clouded soul gem weakens the girl.
// 1 = Clouded (spell power down), 2 = Despairing (spell power further down, more damage taken). Shown as HUD buffs.
int MagicCorruptionTier() {
    { extern bool KitNoCorruptionTier(); if (KitNoCorruptionTier()) return 0; }   // Love Beyond Despair
    if (s_permanent || s_form != FORM_NONE || s_corr <= 0) return 0;
    double p = Pct(); return p >= c_tier2 ? 2 : p >= c_tier1 ? 1 : 0;
}
double MagicCorruptionTaken() { return MagicCorruptionTier() == 2 ? c_tier2Taken : 1; }

static void Announce(const char* what) { DLog("MAGIC: %s (corruption %.1f/%.0f = %.0f%%, form %d, permanent %d)", what, s_corr, CorrMax(), Pct(), s_form, s_permanent); }

// race row for permanent witches: a copy of the player's race with worse growth (Class_Data id 33, a free
// placeholder inside the race range 0..55: the HUD draws the race column only for a race id there; earlier
// builds used 114, which left the column empty - such saves are moved over in EnsureWitchRaceRow)
enum { G_CLASS = 35, RACE_WITCH = 33, RACE_WITCH_OLD = 114 };
static int s_origRace = -1;   // the race before the fall (saved, so the Witch row can be rebuilt after a load)
static RValue* RaceCell(void* p) {
    RValue* v = p ? InstVar(p, V_CLASS) : nullptr;
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr || v->arr->numRows < 1 || v->arr->rows[0].length < 1) return nullptr;
    RValue* race = &v->arr->rows[0].arr[0];
    return (race->kind & 0xFFFFFF) == VALUE_REAL ? race : nullptr;
}
// Class_Data row RACE_WITCH = copy of race `old` with worse growth; false if the id is taken by something else
static void WitchRaceExtras() {
    {   // own icon and passives (abilities 333-335, features.cpp)
        extern int ModSprite(const char*);
        int ic = ModSprite("mg_race_witch");
        if (ic >= 0) GSetReal(G_CLASS, 5, RACE_WITCH, ic);
        GSetReal(G_CLASS, 6, RACE_WITCH, RACE_WITCH); GSetReal(G_CLASS, 7, RACE_WITCH, RACE_WITCH);
        for (int i = 0; i < 3; i++) { GSetReal(G_CLASS, 8 + i, RACE_WITCH, 333 + i); GSetReal(G_CLASS, 11 + i, RACE_WITCH, 1); GSetReal(G_CLASS, 14 + i, RACE_WITCH, 1); }
    }
}
static bool BuildWitchRaceRow(int old) {
    const char* cur = GGetStr(G_CLASS, 0, RACE_WITCH);
    if (cur && !strcmp(cur, "WitchRace")) { WitchRaceExtras(); return true; }
    if (!cur || strcmp(cur, "UninitialisedStringID")) { Log("MAGIC: race id %d not free -> race kept", RACE_WITCH); return false; }
    if (old < 0 || old == RACE_WITCH) return false;
    for (int f = 0; f < 60; f++) { const RValue* s = GGet(G_CLASS, f, old); if (s) CopyValue(GArr(G_CLASS, f, RACE_WITCH), s); }
    GSetStr(G_CLASS, 0, RACE_WITCH, "WitchRace");
    extern const char* ModText(const char* key, const char* fallback);
    GSetStr(G_CLASS, 1, RACE_WITCH, ModText("race_witch", "Witch"));
    GSetStr(G_CLASS, 2, RACE_WITCH, "Witch");
    GSetStr(G_CLASS, 3, RACE_WITCH, ModText("race_witch_desc", "A magical girl whose soul gem turned black for good.#Per level: CON -1, DEF -1, CHM -2, ENG +2. Healing received halved."));
    GSetStr(G_CLASS, 25, RACE_WITCH, ModText("race_witch_essay", "Background#When a soul gem is fully clouded by grief,#the girl it belonged to is gone.#What remains is a witch: a being of curses,#hidden in its own labyrinth."));
    WitchRaceExtras();
    GSetReal(G_CLASS, 4, RACE_WITCH, 0);   // never offered at character creation
    GSetReal(G_CLASS, 6, RACE_WITCH, RACE_WITCH); GSetReal(G_CLASS, 7, RACE_WITCH, RACE_WITCH);   // own line: the HUD skips a race slot whose line is another id
    // per level: CON -1, DEF -1, CHM -2, ENG +2 (fields 40..47 = CON DEF STR ENG DEX SPD INT CHM)
    const int lvl[8] = {-1, -1, 0, 2, 0, 0, 0, -2};
    for (int i = 0; i < 8; i++) GSetReal(G_CLASS, 40 + i, RACE_WITCH, GGetReal(G_CLASS, 40 + i, old) + lvl[i]);
    return true;
}
enum { V_LVLCHM = 1057, V_LVLCON = 1058, V_LVLDEF = 1059, V_LVLDEX = 1060, V_LVLENG = 1061, V_LVLINT = 1062, V_LVLSPD = 1063, V_LVLSTR = 1064, V_LEVEL = 1016 };
static void AddLvl(void* p, int slot, double d) {
    RValue* r = InstVar(p, slot);
    if (r && (r->kind & 0xFFFFFF) == VALUE_REAL) r->real += d;
}
// Magical Girl: ENG +3 once at the start (class base stat, applied by the game's SetUp_Attributes), no per-level growth.
// GrowthFixed in the save's dredmod.ini: 1 = character from an older build that got LvlENG +3 per level (plus the
// levels already gained): that is taken back once; afterwards 2.
static int s_lvlFixed;
static void FixStartGrowth(void* p) {
    if (s_lvlFixed != 1) { s_lvlFixed = 2; return; }
    RValue* lv = InstVar(p, V_LEVEL); RValue* eng = InstVar(p, V_ENG);
    if (!eng || (eng->kind & 0xFFFFFF) != VALUE_REAL) return;
    double level = lv && (lv->kind & 0xFFFFFF) == VALUE_REAL ? lv->real : 1;
    double back = 3 * (level > 1 ? level - 1 : 0);
    AddLvl(p, V_LVLENG, -3);
    eng->real = eng->real - back < 1 ? 1 : eng->real - back;
    Log("MAGIC: old per-level ENG growth removed: LvlENG -3, ENG -%g (level %g) -> %g", back, level, eng->real);
    s_lvlFixed = 2;
}
// A permanent witch keeps her race (the player asked for it): the fall only changes the growth once
// (per level CON -1, DEF -1, CHM -2, ENG +2) and turns on the witch passives (333-335, effects keyed on
// s_permanent, shown as a HUD buff). s_origRace >= 0 marks the growth as applied (saved).
static void BecomeWitchRace(void* p) {
    RValue* race = RaceCell(p);
    if (!race || s_origRace >= 0) return;
    s_origRace = (int)race->real;
    AddLvl(p, V_LVLCON, -1); AddLvl(p, V_LVLDEF, -1); AddLvl(p, V_LVLENG, 2); AddLvl(p, V_LVLCHM, -2);
    Log("MAGIC: permanent witch, race %d kept, growth changed by the mod", s_origRace);
}
// after a load (or anything that resets Class_Data) the row must exist again before the game reads it
static void EnsureWitchRaceRow(void* p) {
    RValue* race = RaceCell(p);
    if (!race || ((int)race->real != RACE_WITCH && (int)race->real != RACE_WITCH_OLD)) return;
    const char* cur = GGetStr(G_CLASS, 0, RACE_WITCH);
    if ((int)race->real == RACE_WITCH && (!cur || strcmp(cur, "WitchRace"))) BuildWitchRaceRow(s_origRace >= 0 ? s_origRace : 1);
    int back = s_origRace >= 0 && s_origRace != RACE_WITCH && s_origRace != RACE_WITCH_OLD ? s_origRace : 1;
    // the game's ReplaceClassSlot sets the race slot up again (abilities, keys, passives); the Lvl* growth stays
    // as it is (it already holds the witch change)
    static const int kLvl[8] = {V_LVLCON, V_LVLDEF, V_LVLSTR, V_LVLENG, V_LVLDEX, V_LVLSPD, V_LVLINT, V_LVLCHM};
    double before[8]; for (int i = 0; i < 8; i++) before[i] = Real(p, kLvl[i]);
    extern GmlScript ReplaceClassSlotFn(); GmlScript rcs = ReplaceClassSlotFn();
    int was = (int)race->real;
    if (rcs) {
        RValue a[4] = {}, r = {}; RValue* aa[4]; double v[4] = {(double)*(int*)((char*)p + 0x78), (double)back, 0, 1};
        for (int i = 0; i < 4; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; }
        rcs(p, p, &r, 4, aa);
    }
    race = RaceCell(p);
    if (race && (int)race->real != back) race->real = back;
    for (int i = 0; i < 8; i++) if (RValue* r = InstVar(p, kLvl[i])) if ((r->kind & 0xFFFFFF) == VALUE_REAL) r->real = before[i];
    s_origRace = back;
    Log("MAGIC: witch race %d -> original race %d given back (%s)", was, back, rcs ? "via ReplaceClassSlot" : "cell only");
}

// HasPassiveCache (player var 856) is sized to the ability count when the character is made: a character from
// before abilities 333-335 existed has a shorter one, and the HUD's race column reading the witch passives
// then stops the game ("second index out of bounds"). Grow it (new entries 0, like the rest).
static void GrowPassiveCache(void* p) {
    RValue* v = p ? InstVar(p, 856) : nullptr;
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr || v->arr->numRows < 1) return;
    int len = v->arr->rows[0].length, need = 345;
    if (len >= need) return;
    extern RValue* ArrElem(RValue*, int);
    for (int i = len; i < need; i++) if (RValue* e = ArrElem(v, i)) SetReal(e, 0);
    Log("MAGIC: HasPassiveCache grown %d -> %d", len, need);
}
// the race row's key bindings (ClassAbilityKey, var 486, row 0) belonged to the old race's active abilities:
// the Witch race has only passives, so nothing on that row may stay bound to a key
static void ClearRaceKeys(void* p) {
    RValue* race = RaceCell(p);
    if (!race || (int)race->real != RACE_WITCH) return;
    RValue* v = InstVar(p, 486);
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr || v->arr->numRows < 1) return;
    ArrayRow* r = &v->arr->rows[0];
    for (int i = 0; i < r->length; i++) if ((r->arr[i].kind & 0xFFFFFF) == VALUE_REAL && r->arr[i].real != -1) {
        Log("MAGIC: witch race slot %d key %g unbound", i, r->arr[i].real); r->arr[i].real = -1; }
}
// Magical Girl slots 2 and 3 are passives now (Soul Gem Resonance, Soul Gem Body): a key bound to them in an
// older save (Grief Seed was an active spell) is released
static void ClearMgPassiveKeys(void* p) {
    int mg = NanohaClassId(); RValue* c = InstVar(p, V_CLASS); RValue* k = InstVar(p, 486);
    if (mg <= 0 || !c || !k || (c->kind & 0xFFFFFF) != VALUE_ARRAY || (k->kind & 0xFFFFFF) != VALUE_ARRAY || !c->arr || !k->arr) return;
    for (int r = 0; r < c->arr->numRows && r < k->arr->numRows; r++) {
        ArrayRow* cr = &c->arr->rows[r];
        if (cr->length < 1 || (cr->arr[0].kind & 0xFFFFFF) != VALUE_REAL || (int)cr->arr[0].real != mg) continue;
        ArrayRow* kr = &k->arr->rows[r];
        for (int s = 1; s <= 2 && s < kr->length; s++) if ((kr->arr[s].kind & 0xFFFFFF) == VALUE_REAL && kr->arr[s].real >= 0) {
            Log("MAGIC: Magical Girl passive slot %d key %g unbound", s + 1, kr->arr[s].real); kr->arr[s].real = -1; }
    }
}
static void Update(void* p) {
    GrowPassiveCache(p);
    EnsureWitchRaceRow(p);   // old saves: the Witch race goes back to the original one
    ClearRaceKeys(p);
    ClearMgPassiveKeys(p);
    FixStartGrowth(p);
    // permanent witch: Witch learned + gauge full
    int w = WitchClassId();
    if (!s_permanent && Pct() >= 99.999 && w > 0 && HasClass(p, w)) {
        s_permanent = 1; s_form = FORM_WITCH; s_flash = 120;
        BecomeWitchRace(p);
        Announce("despair: permanent witch");
    }
    if (s_permanent) s_form = FORM_WITCH;
    // the Half-Witch form needs the gauge; falling below it ends the form
    if (s_form == FORM_HALF && Pct() < c_halfMin * (MagicFormRank() >= 2 ? 0.3 : 0.5)) { s_form = FORM_NONE; s_flash = 60; Announce("half-witch form faded"); }
}

// ---- events from the other hooks ----
void MagicOnEnergySpent(double amount) {
    void* p = PlayerInst();
    if (!p || amount <= 0) return;
    { extern void KitOnEnergySpent(double); KitOnEnergySpent(amount); }   // Magic Gathering
    if (s_permanent) { CurseAdd(p, -amount * c_curseSpend); return; }   // the curse grows on death, not on magic
    extern bool GriefPurified();
    if (GriefPurified()) return;   // Law of Cycles: no corruption while purified
    { extern bool StatusHas(void*, int); if (StatusHas(p, 9 /*ST_ANGELWINGS*/)) return; }
    extern double KitCorruptionMul();
    double mul = (s_form == FORM_WITCH ? (MagicFormRank() >= 2 ? 1.3 : 1.5) : 1) * KitCorruptionMul();
    s_corr += amount * c_gainPerEnergy * mul; Clamp();
    Update(p);
}
// staffs (ExpendEnergy with 2 arguments): the energy they take, and what they wanted beyond the pool
void MagicOnStaffEnergy(double paid, double unpaid) {
    double a = (paid > 0 ? paid * c_staffEnergy : 0) + (unpaid > 0 ? unpaid * c_staffUnpaid : 0);
    if (a > 0) MagicOnEnergySpent(a);
}
// corruption change in % of the gauge (negative purifies); a permanent witch cannot be purified
void MagicAddCorruptionPct(double pct) {
    if (s_permanent && pct < 0) return;
    s_corr += pct * CorrMax() / 100; Clamp();
    Announce(pct < 0 ? "purified" : "corrupted");
}
void MagicAddEnergyPct(void* p, double pct) {
    RValue* e = InstVar(p, V_ENERGY); double em = 0;
    { RValue* m = InstVar(p, 705); if (m && (m->kind & 0xFFFFFF) == VALUE_REAL) em = m->real; }
    if (e && (e->kind & 0xFFFFFF) == VALUE_REAL && em > 0) { e->real += em * pct / 100; if (e->real > em) e->real = em; }
}
void MagicOnLawOfCycles() {
    if (s_permanent) return;   // too late to be saved
    s_corr -= c_lawPurify * CorrMax() / 100; Clamp();
    Announce("Law of Cycles purified");
}
// toggle abilities: returns true if handled
bool MagicToggle(int ability) {
    void* p = PlayerInst();
    if (!p) return false;
    int want = ability == 315 ? FORM_WITCH : ability == 318 ? FORM_HALF : -1;
    if (want < 0) { extern bool AdvToggle(int); return AdvToggle(ability); }
    if (s_permanent) { Announce("permanent witch: cannot change back"); return true; }
    if (s_form == want) { s_form = FORM_NONE; s_flash = 60; SfxPlay("toggle_off", 0.8); Announce("form released"); return true; }
    if (want == FORM_HALF && Pct() < c_halfMin) { Announce("half-witch: not enough corruption"); return true; }
    s_form = want; s_flash = 90;
    SfxPlay(want == FORM_WITCH ? "witch_on" : "halfwitch_on", 0.9);
    { extern void FxCast(int, int, int); FxCast(ability, s_form, 1); }
    Announce(want == FORM_WITCH ? "witch form" : "half-witch form");
    return true;
}
// Soul Gem Resonance (Magical Girl passive, ability slot 2): rank 0 = not learned
static int ResonanceRank() { extern int PlayerClassSlotRank(int, int); int mg = NanohaClassId(); return mg > 0 ? PlayerClassSlotRank(mg, 1) : 0; }
double MagicSpellPowerMul(void* p) {
    double eng = Real(p, V_ENG), in = Real(p, V_INT);
    double m = 1 + c_engDmg * eng + c_intDmg * in;
    int rr = p == PlayerInst() ? ResonanceRank() : 0;
    double em = Real(p, V_ENERGYMAX);
    if (rr > 0 && em > 0 && Real(p, V_ENERGY) >= em * 0.5) m *= rr >= 2 ? 1.2 : 1.1;
    if (p == PlayerInst()) { int t = MagicCorruptionTier(); if (t == 1) m *= c_tier1Spell; else if (t == 2) m *= c_tier2Spell; }
    return m;
}
// Soul Gem Body (Magical Girl passive, ability slot 3): less damage taken, a direct hit restores energy
double MagicSoulBodyTaken(void* p, bool direct) {
    extern int PlayerClassSlotRank(int, int); int mg = NanohaClassId();
    int r = mg > 0 && p == PlayerInst() ? PlayerClassSlotRank(mg, 2) : 0;
    if (r <= 0) return 1;
    if (direct) MagicAddEnergyPct(p, r >= 2 ? 2 : 1);
    return r >= 2 ? 0.85 : 0.9;
}
double MagicHealMul() { return s_permanent ? c_permHealMul : 1; }

// ---- save / load / new run ----
static std::string SideFile(const char* slot) {
    char la[MAX_PATH] = {}; GetEnvironmentVariableA("LOCALAPPDATA", la, MAX_PATH);
    return std::string(la) + "\\Dredgers\\saves\\" + slot + "\\dredmod.ini";
}
static void SaveState(const char* slot) {
    std::string f = SideFile(slot); char b[64];
    snprintf(b, sizeof b, "%.3f", s_corr); WritePrivateProfileStringA("Magic", "Corruption", b, f.c_str());
    snprintf(b, sizeof b, "%d", s_form); WritePrivateProfileStringA("Magic", "Form", b, f.c_str());
    snprintf(b, sizeof b, "%d", s_permanent); WritePrivateProfileStringA("Magic", "Permanent", b, f.c_str());
    snprintf(b, sizeof b, "%d", s_origRace); WritePrivateProfileStringA("Magic", "OriginalRace", b, f.c_str());
    snprintf(b, sizeof b, "%d", s_lvlFixed); WritePrivateProfileStringA("Magic", "GrowthFixed", b, f.c_str());
    snprintf(b, sizeof b, "%.3f", s_curse); WritePrivateProfileStringA("Magic", "Curse", b, f.c_str());
    snprintf(b, sizeof b, "%d", s_curseLv); WritePrivateProfileStringA("Magic", "CurseLevel", b, f.c_str());
    { extern void AdvSave(const char*); AdvSave(f.c_str()); extern void GirlSave(const char*); GirlSave(f.c_str()); }
    DLog("MAGIC: saved to %s", f.c_str());
}
static void LoadState(const char* slot) {
    std::string f = SideFile(slot); char b[64];
    GetPrivateProfileStringA("Magic", "Corruption", "0", b, sizeof b, f.c_str()); s_corr = atof(b); Clamp();
    s_form = GetPrivateProfileIntA("Magic", "Form", 0, f.c_str());
    if (s_form < 0 || s_form > 2) s_form = 0;
    s_permanent = GetPrivateProfileIntA("Magic", "Permanent", 0, f.c_str()) ? 1 : 0;
    if (s_permanent) s_form = FORM_WITCH;
    s_origRace = GetPrivateProfileIntA("Magic", "OriginalRace", -1, f.c_str());
    s_lvlFixed = GetPrivateProfileIntA("Magic", "GrowthFixed", 0, f.c_str());
    GetPrivateProfileStringA("Magic", "Curse", "0", b, sizeof b, f.c_str()); s_curse = atof(b); if (s_curse < 0) s_curse = 0;
    s_curseLv = GetPrivateProfileIntA("Magic", "CurseLevel", 0, f.c_str()); if (s_curseLv < 0) s_curseLv = 0;
    { extern void AdvLoad(const char*); AdvLoad(f.c_str()); extern void GirlLoad(const char*); GirlLoad(f.c_str()); }
    Announce("loaded");
}
bool MagicWitchRace() { return s_permanent != 0; }
void MagicReset() { extern void AdvReset(); AdvReset(); extern void GirlReset(); GirlReset(); s_corr = 0; s_form = 0; s_permanent = 0; s_flash = 0; s_origRace = -1; s_lvlFixed = 0; s_curse = 0; s_curseLv = 0; s_curseFlash = 0; }

static GmlScript o_SaveGame, o_LoadGame, o_Heal, o_Blank;
static const char* SlotArg(int argc, RValue** args) {
    if (argc >= 1 && args[0] && (args[0]->kind & 0xFFFFFF) == VALUE_STRING && args[0]->str && args[0]->str->str) return args[0]->str->str;
    return nullptr;
}
static RValue* __cdecl h_SaveGame(void* self, void* other, RValue* res, int argc, RValue** args) {
    RValue* r = o_SaveGame(self, other, res, argc, args);
    const char* slot = SlotArg(argc, args);
    if (slot && strlen(slot) < 64) { SaveState(slot); extern void TokensSave(const char*); TokensSave(SideFile(slot).c_str()); }
    return r;
}
static RValue* __cdecl h_LoadGame(void* self, void* other, RValue* res, int argc, RValue** args) {
    extern void TokensAfterLoad(const char*);
    RValue* r = o_LoadGame(self, other, res, argc, args);
    extern void ReinjectModData(); ReinjectModData();
    { extern void WpnCheckTable(); WpnCheckTable(); }   // a save brings its own item table (306 items): ours again
    const char* slot = SlotArg(argc, args);
    TokensAfterLoad(slot && strlen(slot) < 64 ? SideFile(slot).c_str() : nullptr);
    if (slot && strlen(slot) < 64) LoadState(slot); else MagicReset();
    return r;
}
static GmlScript o_AddKill;
// AddKill(killerId, enemyKind): every kill; the player's lower the corruption
static RValue* __cdecl h_AddKill(void* self, void* other, RValue* res, int argc, RValue** args) {
    RValue* r = o_AddKill(self, other, res, argc, args);
    void* p = PlayerInst();
    if (p && argc >= 1 && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[0]->real == InstId(p)) {
        s_kills++;
        { extern void KitOnKill(); KitOnKill(); }
        if (s_permanent) {   // the curse feeds on death (capped per second: a crowd at once is not a free level)
            static DWORD win; static double used; DWORD now = GetTickCount();
            if (now - win >= 1000) { win = now; used = 0; }
            double add = c_curseKill; if (used + add > c_curseKillSec) add = c_curseKillSec - used; if (add < 0) add = 0;
            used += add; CurseAdd(p, add);
        }
        if (!s_permanent) {   // at most KillPurifyPerSecond % a second: a crowd killed at once does not wipe the gauge
            static DWORD win; static double used; DWORD now = GetTickCount();
            if (now - win >= 1000) { win = now; used = 0; }
            extern double KitKillPurifyMul(); double kp = c_killPurify * KitKillPurifyMul();
            double pct = kp; if (used + pct > c_killPurifySec * KitKillPurifyMul()) pct = c_killPurifySec * KitKillPurifyMul() - used; if (pct < 0) pct = 0;
            used += pct; s_corr -= pct * CorrMax() / 100; Clamp(); }
        if (int rr = ResonanceRank()) { double e0 = Real(p, V_ENERGY); MagicAddEnergyPct(p, rr >= 2 ? 8 : 5); DLog("MAGIC: resonance rank %d: kill restores energy %.1f -> %.1f", rr, e0, Real(p, V_ENERGY)); }
        DLog("MAGIC: kill #%d -> corruption %.1f%%", s_kills, Pct());
    }
    return r;
}
// Heal(healer, target, amount): a permanent witch receives less healing
static RValue* __cdecl h_Heal(void* self, void* other, RValue* res, int argc, RValue** args) {
    void* p = PlayerInst();
    {   // curse halves healing on anyone
        extern double StatusHealMul(void*); extern void* WorldInst(int);
        void* t = argc >= 3 && (args[1]->kind & 0xFFFFFF) == VALUE_REAL ? WorldInst((int)args[1]->real) : nullptr;
        extern double KitHealMul(bool, void*);
        bool byP = p && argc >= 1 && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[0]->real == InstId(p);
        double hm = t ? StatusHealMul(t) * KitHealMul(byP, t) : 1;
        if (t && (args[2]->kind & 0xFFFFFF) == VALUE_REAL && args[2]->real > 0 && hm != 1) {
            RValue amt = *args[2]; amt.real *= hm * (s_permanent && t == p ? c_permHealMul : 1);
            RValue* a2[16]; int n = argc < 16 ? argc : 16;
            for (int i = 0; i < n; i++) a2[i] = args[i];
            a2[2] = &amt;
            return o_Heal(self, other, res, n, a2);
        }
    }
    if (s_permanent && p && argc >= 3 && (args[1]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[1]->real == InstId(p) &&
        (args[2]->kind & 0xFFFFFF) == VALUE_REAL && args[2]->real > 0) {
        RValue amt = *args[2]; amt.real *= c_permHealMul;
        DLog("MAGIC: permanent witch heal %.2f -> %.2f", args[2]->real, amt.real);
        RValue* a2[16]; int n = argc < 16 ? argc : 16;
        for (int i = 0; i < n; i++) a2[i] = args[i];
        a2[2] = &amt;
        return o_Heal(self, other, res, n, a2);
    }
    return o_Heal(self, other, res, argc, args);
}
// the toggle abilities run Incantation_Blank; ours are recognised through ShoutIncantation
int TakeModCast(int argc, RValue** args, int* rank);
static RValue* __cdecl h_Blank(void* self, void* other, RValue* res, int argc, RValue** args) {
    int rank, ab = TakeModCast(argc, args, &rank);
    if (ab >= 0) {
        extern bool MgCooldownTake(int); extern bool MgSpellCast(int, void*, void*, int, double); extern void* WorldInst(int);
        void* caster = argc >= 1 && (args[0]->kind & 0xFFFFFF) == VALUE_REAL ? WorldInst((int)args[0]->real) : nullptr;
        void* target = argc >= 2 && (args[1]->kind & 0xFFFFFF) == VALUE_REAL ? WorldInst((int)args[1]->real) : nullptr;
        double power = argc >= 4 && (args[3]->kind & 0xFFFFFF) == VALUE_REAL ? args[3]->real : -1;
        static int logged; if (logged < 6) { logged++; DLog("BLANK: ability %d argc %d caster %p target %p power %.2f", ab, argc, caster, target, power); }
        bool own = caster && caster == PlayerInst();
        if (own && !MgCooldownTake(ab)) { if (res) { res->kind = VALUE_REAL; res->real = 0; } return res; }
        if (MagicToggle(ab) || MgSpellCast(ab, caster ? caster : PlayerInst(), target, rank, power)) { if (res) { res->kind = VALUE_REAL; res->real = 0; } return res; }
    }
    return o_Blank(self, other, res, argc, args);
}

// ---- HUD: gauge under the floor / level box (GUI layer, Camera Draw GUI End) ----
typedef void (__cdecl* EventFn)(void* self, void* other);
static EventFn o_CamGui;
int g_forceGaugeTip;   // autotest 'gaugetip 1'
static void DrawGauge() {
    void* p = PlayerInst();
    if (!p || !GmlDrawAvailable()) return;
    if (Real(p, V_HEALTH) <= 0) return;   // dead: defeat screen / main menu
    double X0, Y0, W, H; extern void GuiVisibleRect(double*, double*, double*, double*); GuiVisibleRect(&X0, &Y0, &W, &H);
    if (W < 100 || H < 100) return;
    {   // hidden while the class tree (HUD LearningClass, var 1007) covers the play area
        extern void* HudInst(); extern bool g_hudHooked; void* hud = HudInst();
        if (g_hudHooked && !hud) return;   // no game HUD (defeat screen, main menu): no gauge either
        RValue* lc = hud ? InstVar(hud, 1007) : nullptr;
        if (lc && (lc->kind & 0xFFFFFF) == VALUE_REAL && lc->real != 0) return;
    }
    // anchored to the right-hand HUD column (fractions measured at 1280x720)
    // top-left corner of the play area (the floor / level box holds the key icons)
    // a slim bar: 120 x 6 at 1280x720, scaled with the visible GUI height
    // The game's HUD is laid out from (0,0) in a 1280-wide space (x3 on a 3840-wide screen, where the
    // window can be shorter than the GUI: its top rows may be cut, so the height is not used).
    if (X0 < 0) { W += X0; X0 = 0; } if (Y0 < 0) Y0 = 0;
    double u = W / 1280.0;
    double x1 = X0 + 15 * u, x2 = x1 + 120 * u, y1 = Y0 + 36 * u, y2 = y1 + 6 * u;
    if (s_permanent) {   // the curse gauge: dark red, its level, a flash on each new level
        double f = s_curse / CurseMax(); if (f > 1) f = 1;
        DrawAlpha(1);
        DrawRect(x1 - 1, y1 - 1, x2 + 1, y2 + 1, 0x140A1E, false);
        if (f > 0) DrawRect(x1, y1, x1 + (x2 - x1) * f, y2, 0x2814A0, false);
        if (f > 0) { DrawAlpha(0.5); DrawRect(x1, y1, x1 + (x2 - x1) * f, y1 + (y2 - y1) * 0.4, 0x5A3CDC, false); DrawAlpha(1); }
        DrawRect(x1 - 1, y1 - 1, x2 + 1, y2 + 1, 0x6E2896, true);
        if (s_curseFlash > 0) { DrawAlpha(s_curseFlash / 150.0 * 0.7); DrawRect(x1 - 4, y1 - 4, x2 + 4, y2 + 4, 0x3C28DC, true); DrawRect(x1 - 2, y1 - 2, x2 + 2, y2 + 2, 0x3C28DC, true); s_curseFlash--; }
        DrawAlpha(1);
        char t[128]; extern const char* ModText(const char* key, const char* fallback);
        snprintf(t, sizeof t, ModText("hud_curse", "Curse Lv %d  %d/%d"), s_curseLv, (int)(s_curse + 0.5), (int)(CurseMax() + 0.5));
        bool cjk = false; for (const char* q = t; *q; q++) if ((unsigned char)*q >= 0x80) { cjk = true; break; }
        extern int HudFont(bool); extern void DrawSetFont(int);
        DrawSetFont(HudFont(cjk)); DrawAlign(0, 2);
        double sc = (cjk ? 1.2 : 0.8) * u;
        DrawText(x1 + 1, y1 - 1, t, sc, 0x000000, 0.8); DrawText(x1, y1 - 2, t, sc, 0xB4A0FF, 1);
        DrawAlign(0, 0);
        double mx, my; extern bool MouseGui(double*, double*);
        if (g_forceGaugeTip || MouseGui(&mx, &my) && mx >= x1 - 4 && mx <= x2 + 4 && my >= y1 - 16 * u && my <= y2 + 4) {
            char tip[600];
            snprintf(tip, sizeof tip, ModText("hud_curse_tip",
                "Curse: a witch forever, the soul gem is gone.#Each kill feeds it %.0f (at most %.0f a second).#Each point of energy spent takes %.1f away.#Full gauge: next curse level,#+%d skill point, +%d attribute point,#damage +%.0f%% per level (now +%.0f%%)."),
                c_curseKill, c_curseKillSec, c_curseSpend, c_curseSkillPts, c_curseAttrPts, c_curseDmg * 100, c_curseDmg * 100 * s_curseLv);
            int lines = 1; for (const char* q = tip; *q; q++) if (*q == '#') lines++;
            bool cj = false; for (const char* q = tip; *q; q++) if ((unsigned char)*q >= 0x80) { cj = true; break; }
            DrawSetFont(HudFont(cj));
            double ts = (cj ? 1.2 : 0.8) * u, lh = (cj ? 13 : 11) * u;
            double bx = x1, by = y2 + 6 * u, bw = 260 * u, bh = lines * lh + 8 * u;
            DrawAlpha(0.88); DrawRect(bx, by, bx + bw, by + bh, 0x140A1E, false);
            DrawAlpha(1); DrawRect(bx, by, bx + bw, by + bh, 0x6E2896, true);
            const char* q = tip; double ly = by + 4 * u;
            while (*q) {
                const char* e = strchr(q, '#'); size_t n = e ? (size_t)(e - q) : strlen(q);
                char ln[200]; if (n >= sizeof ln) n = sizeof ln - 1; memcpy(ln, q, n); ln[n] = 0;
                DrawText(bx + 5 * u, ly, ln, ts, 0xFFFFFF, 1);
                ly += lh; q += n; if (*q == '#') q++;
            }
        }
        return;
    }
    double f = Pct() / 100.0;
    int col = s_form == FORM_WITCH ? 0x8C3CAA : s_form == FORM_HALF ? 0x82AA6E : 0xFFC0E0;   // BGR
    if (f >= c_halfMin / 100.0 && s_form == FORM_NONE) col = 0x6E5AD2;
    DrawAlpha(1);
    DrawRect(x1 - 1, y1 - 1, x2 + 1, y2 + 1, 0x302020, false);
    if (f > 0) DrawRect(x1, y1, x1 + (x2 - x1) * f, y2, col, false);
    double hm = x1 + (x2 - x1) * c_halfMin / 100.0;
    DrawRect(hm, y1, hm + 1, y2, 0xFFFFFF, false);
    if (s_flash > 0) { DrawAlpha(s_flash / 120.0 * 0.6); DrawRect(x1 - 3, y1 - 3, x2 + 3, y2 + 3, 0xFFFFFF, true); s_flash--; }
    DrawAlpha(1);
    char t[128];
    extern const char* ModText(const char* key, const char* fallback);
    const char* st = s_permanent ? ModText("hud_permanent", "Witch!") : s_form == FORM_WITCH ? ModText("hud_witch", "Witch") :
                     s_form == FORM_HALF ? ModText("hud_half", "Half-Witch") : "";
    snprintf(t, sizeof t, "%s %d/%d %s", ModText("hud_corruption", "Corruption"), (int)(s_corr + 0.5), (int)(CorrMax() + 0.5), st);
    bool cjk = false; for (const char* q = t; *q; q++) if ((unsigned char)*q >= 0x80) { cjk = true; break; }
    extern int HudFont(bool); extern void DrawSetFont(int);
    int font = HudFont(cjk);
    DrawSetFont(font);
    DrawAlign(0, 2);
    double sc = (cjk ? 1.2 : 0.8) * u;   // the CJK font is small (8pt)
    DrawText(x1 + 1, y1 - 1, t, sc, 0x000000, 0.8);   // shadow
    DrawText(x1, y1 - 2, t, sc, 0xFFFFFF, 1);
    DrawAlign(0, 0);
    // hover: what the gauge means
    double mx, my; extern bool MouseGui(double*, double*);
    extern int g_forceGaugeTip;
    if (g_forceGaugeTip || MouseGui(&mx, &my) && mx >= x1 - 4 && mx <= x2 + 4 && my >= y1 - 16 * u && my <= y2 + 4) {
        char tip[600];
        snprintf(tip, sizeof tip, ModText("hud_corruption_tip",
            "Corruption: each point of energy spent adds %.1f.#Witch form: x1.5.#Each kill purifies %.1f%% (capped per second).#Staff energy counts too, even when the pool is short.#Half-Witch from %.0f%%.#Normal form: 60%% spell power -10%%,#85%% spell power -25%%, damage taken +15%%.#Full gauge with Witch learned: witch forever."),
            c_gainPerEnergy, c_killPurify, c_halfMin);
        DrawAlign(0, 0);
        int lines = 1; for (const char* q = tip; *q; q++) if (*q == '#') lines++;
        bool cj = false; for (const char* q = tip; *q; q++) if ((unsigned char)*q >= 0x80) { cj = true; break; }
        DrawSetFont(HudFont(cj));
        double ts = (cj ? 1.2 : 0.8) * u, lh = (cj ? 13 : 11) * u;
        double bx = x1, by = y2 + 6 * u, bw = 260 * u, bh = lines * lh + 8 * u;
        DrawAlpha(0.85); DrawRect(bx, by, bx + bw, by + bh, 0x201818, false);
        DrawAlpha(1); DrawRect(bx, by, bx + bw, by + bh, 0x806070, true);
        // draw line by line ('#' is the line break, like the game's own texts)
        const char* q = tip; double ly = by + 4 * u;
        while (*q) {
            const char* e = strchr(q, '#'); size_t n = e ? (size_t)(e - q) : strlen(q);
            char ln[200]; if (n >= sizeof ln) n = sizeof ln - 1; memcpy(ln, q, n); ln[n] = 0;
            DrawText(bx + 5 * u, ly, ln, ts, 0xFFFFFF, 1);
            ly += lh; q += n; if (*q == '#') q++;
        }
    }
}
static void __cdecl h_CamGui(void* self, void* other) {
    o_CamGui(self, other);
    { extern void GirlKeysGui(void*); GirlKeysGui(self); }   // the Key Bindings page buttons (girlkeys.cpp)
    { extern void TreeTipGui(); TreeTipGui(); }              // kit ability tooltips on the class tree (tree.cpp)
    { extern void AutoCastGui(); AutoCastGui(); }            // auto spells / sequence messages (autocast.cpp)
    { extern void SpheresTick(); SpheresTick(); }
    { extern void TokensTick(); TokensTick(); }
    { extern void WpnCheckTable(); WpnCheckTable(); }
    void* p = PlayerInst();
    int mg = NanohaClassId();
    extern void ModDataGuard(); ModDataGuard();
    if (p && mg > 0 && HasClass(p, mg)) { Update(p); DrawGauge(); }
}

static void HookOne(const char* name, void* fn, void** orig) {
    void* t = FindScript(name);
    if (!t || MH_CreateHook(t, fn, orig) != MH_OK || MH_EnableHook(t) != MH_OK) { Log("MAGIC: hook %s failed", name); *orig = nullptr; }
}
void MagicInit() {
    LoadMagicConfig();
    HookOne("gml_Script_SaveGame", (void*)h_SaveGame, (void**)&o_SaveGame);
    HookOne("gml_Script_LoadGame", (void*)h_LoadGame, (void**)&o_LoadGame);
    HookOne("gml_Script_AddKill", (void*)h_AddKill, (void**)&o_AddKill);
    HookOne("gml_Script_Heal", (void*)h_Heal, (void**)&o_Heal);
    HookOne("gml_Script_Incantation_Blank", (void*)h_Blank, (void**)&o_Blank);
    HookOne("gml_Object_Camera_Draw_75", (void*)h_CamGui, (void**)&o_CamGui);
    { extern void TokensInit(); TokensInit(); }
    { extern void AdvInit(); AdvInit(); }
    Log("MAGIC: ready (gain %.2f/energy, kill -%.1f%%, half-witch at %.0f%%, max %.0f+%.1fCON+%.1fENG+%.1fINT)", c_gainPerEnergy, c_killPurify, c_halfMin, c_maxBase, c_maxCon, c_maxEng, c_maxInt);
}
// debug / autotest
void MagicDebugSet(double corr, int form) { s_corr = corr * CorrMax() / 100; Clamp();   // corr in percent
 if (form == 9) { s_permanent = 0; form = 0; }   // test only: undo a permanent witch
 if (form >= 0 && form <= 2) s_form = form; Update(PlayerInst()); Announce("debug set"); }
void MagicDebugCurse(double pts) { CurseAdd(PlayerInst(), pts); }
void MagicDebugLog() { { void* pp = PlayerInst(); DLog("MAGIC: curse level %d, %.1f/%.0f, skill points %.0f, attribute points %.0f", s_curseLv, s_curse, CurseMax(), pp ? Real(pp, 1411) : -1, pp ? Real(pp, 317) : -1); } Announce("state"); void* p = PlayerInst(); DLog("MAGIC: player HP %.1f / %.1f", Real(p, V_HEALTH), Real(p, V_HEALTHMAX)); }

int MagicFormRank() {
    extern int PlayerClassSlotRank(int, int);
    if (s_form == FORM_WITCH) { int w = WitchClassId(); return w > 0 ? PlayerClassSlotRank(w, 0) : 0; }
    if (s_form == FORM_HALF) { int h = HalfWitchClassId(); return h > 0 ? PlayerClassSlotRank(h, 0) : 0; }
    return 0;
}
