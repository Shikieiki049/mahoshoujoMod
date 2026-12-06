// DredMod: the player's mod statuses (status.cpp) shown in the HUD buff row (top right of the play area)
// exactly like vanilla buffs: each status type gets its own Buff_Data row (ids 190+, after the vanilla
// 0..189) whose behaviour script is Buff_None, and a real buff instance made with the game's own
// CreateBuff(owner, target, buffId, time, stacks, rank). The HUD then draws the icon, the remaining-time
// sweep and the tooltip itself. Every frame the instance's Time / TimeMax follow the status; when the
// status ends Time drops to 0 and the buff's own Step removes it. All effects stay in status.cpp.
#include "gml.h"
#include "MinHook.h"
#include "status.h"
#include <stdio.h>
#include <string.h>

RValue* InstVar(void* inst, int slot);
void* FindInstance(int id);
void* PlayerInst();
int InstId(void* inst);
extern const char* ModText(const char* key, const char* fallback);
extern int ModSprite(const char* n);

enum { G_BUFF = 31, BUFF_BASE = 190, SCRIPT_BUFF_NONE = 628, V_TIME = 1602, V_TIMEMAX = 1606 };
static GmlScript o_CreateBuff;

struct BuffDef { const char* key; const char* name; const char* desc; int frame; bool debuff; };
// frame: icon in mg_abilities_spr (ability id - 303; 33 = Starlight Breaker)
static const BuffDef kBuffs[ST_COUNT] = {
    {"transform", "Transformed", "Damage taken -20%, energy regenerates.", 0, false},
    {"bind", "Bound", "Ribbons slow every action.", 1, true},
    {"paralyze", "Paralyzed", "Cannot move.", 9, true},
    {"timestop", "Time Stopped", "Frozen in time.", 6, true},
    {"curse", "Cursed", "Takes damage every second, healing halved.", 14, true},
    {"bless", "Blessed", "Restores health every second.", 4, false},
    {"erosion", "Eroded", "Damage taken +25%.", 17, true},
    {"sonic", "Sonic Form", "Acts 35% faster.", 10, false},
    {"devilwings", "Devil Wings", "Damage taken -30%, hits spread a curse.", 21, false},
    {"angelwings", "Angel Wings", "Damage taken -20%.", 20, false},
    {"charge", "Charging", "Starlight Breaker is gathering magic.", 33, false},
    {"slow", "Slowed", "Time flows slower around you.", 47, true},
    {"noheal", "No Healing", "Cannot be healed.", 62, true},
    {"restrict", "Restricted", "Bound by Restrict Lock: Divine Buster +25%.", 43, true},
    {"painless", "Pain Suppression", "Damage +25%, DEF +3, SPD +3, regenerates 4% health/s, immune to slow and bind.", 80, false},
};
// cooldowns of the longer mod spells are shown as buffs too (rows after the statuses): "Cooldown: <spell>"
static const int kCd[] = {196, 303, 308, 309, 311, 314, 316, 319, 321, 322, 323, 324, 325, 326, 327, 328, 329, 330, 331, 336, 339, 313, 346, 349, 352, 355, 364, 367, 370, 373, 376, 379, 381, 382, 383, 384, 385, 387, 388, 391, 394, 397};
// lasting states of the soul gem (magic.cpp), shown with a full sweep while they hold
static const BuffDef kGem[] = {
    {"clouded", "Clouded Soul Gem", "Corruption 60%+: spell power -10%.#Kill enemies to purify the gem.", 1, true},
    {"despair", "Despairing", "Corruption 85%+: spell power -25%, damage taken +15%.#Kill enemies to purify the gem.", 14, true},
    {"permwitch", "Witch", "The soul gem turned black for good.#Witch form forever, healing received halved,#witch passives: Labyrinth, Body of Grief, Lord of Familiars.", 12, true},
};
// toggles that are ON (the spell's own icon, "<spell>: on"): witch / half-witch form, the three Fangs stances,
// Blaster System, Sonic Drive. Cast the spell again to switch it off.
struct TogDef { int ab; const char* key; const char* suffix; };
static const TogDef kTog[] = {
    {315, "tog_on", "On"}, {318, "tog_on", "On"},
    {320, "tog_str", "STR"}, {320, "tog_dex", "DEX"}, {320, "tog_spd", "SPD"},
    {338, "tog_on", "On"}, {341, "tog_on", "On"},
    {344, "tog_on", "On"}, {347, "tog_on", "On"}, {350, "tog_on", "On"}, {353, "tog_on", "On"}, {356, "tog_on", "On"}, {359, "tog_on", "On"},
    {362, "tog_on", "On"}, {365, "tog_on", "On"}, {368, "tog_on", "On"}, {371, "tog_on", "On"}, {374, "tog_on", "On"}, {377, "tog_on", "On"},
    {389, "tog_on", "On"}, {392, "tog_on", "On"}, {395, "tog_on", "On"},
};
enum { N_TOG_ADV = 7 };
enum { N_CD = sizeof kCd / sizeof *kCd, N_GEM = sizeof kGem / sizeof *kGem, N_TOG = sizeof kTog / sizeof *kTog,
       GEM0 = ST_COUNT + N_CD, TOG0 = GEM0 + N_GEM, N_ROWS = TOG0 + N_TOG, CD_MIN_FRAMES = 5 * 60, GEM_FRAMES = 600 };
static int s_inst[N_ROWS];     // buff instance id per row on the player (0 none, -1 CreateBuff refused)
static int s_retry[N_ROWS];
static int s_player = -1;

static bool RowOk(int t) { const char* k = GGetStr(G_BUFF, 0, BUFF_BASE + t); return k && !strncmp(k, "DredMod_", 8); }
// (Re)writes our rows. Called after the language is applied and whenever a row is missing (the game may rebuild Buff_Data).
void BuffUiDefine() {
    int spr = ModSprite("mg_abilities_spr");
    if (spr < 0) { Log("BUFFUI: mg_abilities_spr missing -> no HUD buffs"); return; }
    const char* k0 = GGetStr(G_BUFF, 0, 71); const char* k1 = GGetStr(G_BUFF, 0, 23);
    if (!k0 || strcmp(k0, "SPDBoost") || !k1 || strcmp(k1, "Stun")) { Log("BUFFUI: Buff_Data templates not found -> no HUD buffs"); return; }
    for (int t = 0; t < ST_COUNT + N_GEM; t++) {
        const BuffDef& b = t < ST_COUNT ? kBuffs[t] : kGem[t - ST_COUNT]; int id = BUFF_BASE + (t < ST_COUNT ? t : GEM0 + t - ST_COUNT);
        int tmpl = b.debuff ? 23 : 71;   // Stun (debuff) / SPDBoost (buff): flags and display fields
        for (int f = 0; f < 16; f++) { const RValue* v = GGet(G_BUFF, f, tmpl); if (v) CopyValue(GArr(G_BUFF, f, id), v); }
        char key[48]; snprintf(key, sizeof key, "DredMod_%s", b.key);
        char nk[48], dk[48]; snprintf(nk, sizeof nk, "buff_%s", b.key); snprintf(dk, sizeof dk, "buffd_%s", b.key);
        GSetStr(G_BUFF, 0, id, key);
        GSetReal(G_BUFF, 1, id, SCRIPT_BUFF_NONE);
        GSetStr(G_BUFF, 2, id, ModText(nk, b.name));
        GSetStr(G_BUFF, 4, id, ModText(dk, b.desc));
        GSetStr(G_BUFF, 5, id, "");
        GSetReal(G_BUFF, 8, id, spr);
        GSetReal(G_BUFF, 9, id, b.frame);
    }
    for (int k = 0; k < N_CD; k++) {   // cooldown rows: the spell's own icon, debuff look
        int id = BUFF_BASE + ST_COUNT + k, ab = kCd[k];
        for (int f = 0; f < 16; f++) { const RValue* v = GGet(G_BUFF, f, 23); if (v) CopyValue(GArr(G_BUFF, f, id), v); }
        char key[48]; snprintf(key, sizeof key, "DredMod_cd%d", ab);
        const char* an = GGetStr(20, 1, ab); char nm[160]; snprintf(nm, sizeof nm, "%s%s", ModText("buff_cd", "Cooldown: "), an ? an : "?");
        GSetStr(G_BUFF, 0, id, key);
        GSetReal(G_BUFF, 1, id, SCRIPT_BUFF_NONE);
        GSetStr(G_BUFF, 2, id, nm);
        GSetStr(G_BUFF, 4, id, ModText("buffd_cd", "The spell can be cast again when this runs out."));
        GSetStr(G_BUFF, 5, id, "");
        GSetReal(G_BUFF, 8, id, GGetReal(20, 10, ab, spr));
        GSetReal(G_BUFF, 9, id, GGetReal(20, 11, ab, 0));
    }
    for (int k = 0; k < N_TOG; k++) {   // toggles: the spell's own icon, buff look
        int id = BUFF_BASE + TOG0 + k, ab = kTog[k].ab;
        for (int f = 0; f < 16; f++) { const RValue* v = GGet(G_BUFF, f, 71); if (v) CopyValue(GArr(G_BUFF, f, id), v); }
        char key[48]; snprintf(key, sizeof key, "DredMod_tog%d_%d", ab, k);
        const char* an = GGetStr(20, 1, ab); char nm[160]; snprintf(nm, sizeof nm, "%s: %s", an ? an : "?", ModText(kTog[k].key, kTog[k].suffix));
        GSetStr(G_BUFF, 0, id, key);
        GSetReal(G_BUFF, 1, id, SCRIPT_BUFF_NONE);
        GSetStr(G_BUFF, 2, id, nm);
        GSetStr(G_BUFF, 4, id, ModText("buffd_tog", "Switched on. Use the spell again to switch it off."));
        GSetStr(G_BUFF, 5, id, "");
        GSetReal(G_BUFF, 8, id, GGetReal(20, 10, ab, spr));
        GSetReal(G_BUFF, 9, id, GGetReal(20, 11, ab, 0));
    }
    static bool logged; if (!logged) { logged = true; Log("BUFFUI: %d HUD buff rows at %d..%d", N_ROWS, BUFF_BASE, BUFF_BASE + N_ROWS - 1); }
}

static void SetVar(void* inst, int slot, double v) { RValue* r = InstVar(inst, slot); if (r && (r->kind & 0xFFFFFF) == VALUE_REAL) r->real = v; }

void BuffUiSync() {
    if (!o_CreateBuff) return;
    void* p = PlayerInst();
    int pid = p ? InstId(p) : -1;
    if (pid != s_player) { memset(s_inst, 0, sizeof s_inst); s_player = pid; }   // new character / floor reload
    if (!p) return;
    int types[64], fr[64], tot[64];
    int n = StatusListFrames(p, types, fr, tot, 32);
    { extern int MgCooldownFrames(int, int*);
      for (int k = 0; k < N_CD && n < 64; k++) { int total = 0, left = MgCooldownFrames(kCd[k], &total);
          if (left > 0 && total >= CD_MIN_FRAMES) { types[n] = ST_COUNT + k; fr[n] = left; tot[n] = total; n++; } } }
    { extern int MagicCorruptionTier(); extern bool MagicPermanent();
      int g = MagicPermanent() ? 2 : MagicCorruptionTier() - 1;
      if (g >= 0 && n < 64) { types[n] = GEM0 + g; fr[n] = GEM_FRAMES; tot[n] = GEM_FRAMES; n++; } }
    { extern int MagicForm(); extern bool MagicPermanent(); extern int AdvFang(); extern bool AdvBlaster(), AdvDrive();
      bool on[N_TOG] = {MagicForm() == 1 && !MagicPermanent(), MagicForm() == 2, AdvFang() == 1, AdvFang() == 2, AdvFang() == 3, AdvBlaster(), AdvDrive()};
      extern bool KitToggleOn(int); for (int k = N_TOG_ADV; k < N_TOG; k++) on[k] = KitToggleOn(kTog[k].ab);
      for (int k = 0; k < N_TOG && n < 64; k++) if (on[k]) { types[n] = TOG0 + k; fr[n] = GEM_FRAMES; tot[n] = GEM_FRAMES; n++; } }
    bool live[N_ROWS] = {};
    for (int i = 0; i < n; i++) {
        int t = types[i]; if (t < 0 || t >= N_ROWS || fr[i] <= 0) continue;
        live[t] = true;
        void* b = s_inst[t] > 0 ? FindInstance(s_inst[t]) : nullptr;
        if (s_inst[t] < 0 && ++s_retry[t] >= 30) { s_inst[t] = 0; s_retry[t] = 0; }   // refused: retry once a stale one is gone
        if (!b && s_inst[t] == 0) {
            if (!RowOk(t)) BuffUiDefine();
            if (!RowOk(t)) { s_inst[t] = -1; continue; }
            RValue a[6] = {}, r = {}; RValue* aa[6];
            double v[6] = {(double)pid, (double)pid, (double)(BUFF_BASE + t), (double)fr[i], 1, 1};
            for (int k = 0; k < 6; k++) { a[k].kind = VALUE_REAL; a[k].real = v[k]; aa[k] = &a[k]; }
            RValue* res = o_CreateBuff(p, p, &r, 6, aa);
            int id = res && (res->kind & 0xFFFFFF) == VALUE_REAL ? (int)res->real : -1;
            b = id > 0 ? FindInstance(id) : nullptr;
            s_inst[t] = b ? id : -1;   // -1: refused (one is already there, e.g. from a save, and expires in its Step)
            DLog("BUFFUI: row %d -> buff instance %d", t, id);
        }
        if (b) { SetVar(b, V_TIME, fr[i]); SetVar(b, V_TIMEMAX, tot[i]); }
    }
    for (int t = 0; t < N_ROWS; t++) if (!live[t] && s_inst[t]) {
        void* b = s_inst[t] > 0 ? FindInstance(s_inst[t]) : nullptr;
        if (b) SetVar(b, V_TIME, 0);   // the buff's Step removes it
        s_inst[t] = 0;
    }
}

// ---- research aid (autotest buffrow): Buff_Data rows ----
static void FmtV(char* b, size_t n, const RValue* v) {
    if (!v) snprintf(b, n, "-");
    else if ((v->kind & 0xFFFFFF) == VALUE_REAL) snprintf(b, n, "%g", v->real);
    else if ((v->kind & 0xFFFFFF) == VALUE_STRING && v->str) snprintf(b, n, "'%.24s'", v->str->str);
    else snprintf(b, n, "k%d", v->kind & 0xFFFFFF);
}
static RValue* __cdecl h_CreateBuff(void* self, void* other, RValue* res, int argc, RValue** args) {
    return o_CreateBuff(self, other, res, argc, args);   // hooked only to own a callable original
}
void BuffDumpRow(int id) {
    if (id < 0) {   // list every row key
        char b[3000]; int m = snprintf(b, sizeof b, "BUFFRE: keys:"); int last = -1;
        for (int i = 0; i < 400 && m < 2900; i++) { const char* k = GGetStr(G_BUFF, 0, i); if (k) { last = i; m += snprintf(b + m, sizeof b - m, " %d=%.12s", i, k); } }
        Log("%s (last %d)", b, last); return;
    }
    char b[1500]; int m = snprintf(b, sizeof b, "BUFFRE: Buff_Data row %d:", id);
    for (int f = 0; f < 16 && m < 1400; f++) { char t[64]; FmtV(t, sizeof t, GGet(G_BUFF, f, id)); m += snprintf(b + m, sizeof b - m, " %d=%s", f, t); }
    Log("%s", b);
}
// A save keeps buff instances but not our statuses: a mod buff we are not tracking (loaded from a save,
// or left on a previous character) expires at once instead of showing an effect that is not there.
typedef void (__cdecl* EventFn)(void* self, void* other);
static EventFn o_BuffStep;
static void __cdecl h_BuffStep(void* self, void* other) {
    RValue* id = self ? InstVar(self, 394) : nullptr;   // BuffID
    if (id && (id->kind & 0xFFFFFF) == VALUE_REAL && id->real >= BUFF_BASE && id->real < BUFF_BASE + N_ROWS) {
        int t = (int)id->real - BUFF_BASE;
        RValue* tm = InstVar(self, V_TIME);
        if (s_inst[t] != InstId(self) && tm && (tm->kind & 0xFFFFFF) == VALUE_REAL && tm->real > 0) { SetVar(self, V_TIME, 0); DLog("BUFFUI: orphan buff row %d (%d) expired", t, InstId(self)); }
    }
    o_BuffStep(self, other);
}
void BuffUiInit() {
    void* s = FindScript("gml_Object_BuffParent_Step_0");
    if (!(s && MH_CreateHook(s, (void*)h_BuffStep, (void**)&o_BuffStep) == MH_OK && MH_EnableHook(s) == MH_OK)) { Log("BUFFUI: BuffParent Step hook failed -> no HUD buffs"); return; }
    void* t = FindScript("gml_Script_CreateBuff");
    if (t && MH_CreateHook(t, (void*)h_CreateBuff, (void**)&o_CreateBuff) == MH_OK && MH_EnableHook(t) == MH_OK) Log("BUFFUI: CreateBuff hooked");
    else { Log("BUFFUI: CreateBuff hook failed -> no HUD buffs"); o_CreateBuff = nullptr; }
}
