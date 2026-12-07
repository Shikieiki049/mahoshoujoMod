// DredMod proxy d3dx9_43.dll — bootstrap: logging, script table, hooks, runtime dumper.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <math.h>
#include <unordered_map>
#include <tuple>
#include "MinHook.h"
#include "gml.h"
#include <functional>
#include <math.h>

static HMODULE g_self;
uintptr_t g_base;
extern void InjectClasses();  // features.cpp
static bool g_helpers;
static FILE* g_log;
bool g_debugMode;
static std::string g_dir;  // game dir with trailing slash
std::string g_modDir;     // DredMod dir with trailing slash

// RVAs for the 2024-07-13 build (verified at runtime before use)
static const uintptr_t RVA_SCRIPT_TABLE = 0xEDA0AC;
static const uintptr_t RVA_GLOBAL_INST = 0x15EC950;

void Log(const char* fmt, ...) {
    if (!g_log) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(g_log, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a; va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a);
    fputc('\n', g_log);
    // flushing every line costs frames when debug logging is busy: flush at most once a second, and
    // always for crash / test / exit lines (the process may end right after them)
    static DWORD s_lastFlush; DWORD now = GetTickCount();
    if (now - s_lastFlush >= 1000 || !strncmp(fmt, "CRASH", 5) || !strncmp(fmt, "AT:", 3) || !strncmp(fmt, "EXIT", 4)) { fflush(g_log); s_lastFlush = now; }
}

static bool PageReadable(uintptr_t a) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery((void*)a, &mbi, sizeof mbi)) return false;
    return mbi.State == MEM_COMMIT && !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD));
}
// Checks every page touched by [p, p+n) — regions may split at page boundaries after writes.
static bool Readable(const void* p, size_t n) {
    if (!p) return false;
    uintptr_t a = (uintptr_t)p & ~(uintptr_t)0xFFF, e = ((uintptr_t)p + (n ? n : 1) - 1) & ~(uintptr_t)0xFFF;
    for (; a <= e; a += 0x1000) if (!PageReadable(a)) return false;
    return true;
}

// ---------------- script table ----------------
static std::unordered_map<std::string, void*> g_scripts;
static bool LoadScriptTable() {
    auto* e = (uintptr_t*)(g_base + RVA_SCRIPT_TABLE);
    for (int i = 0; i < 4000; i++, e += 2) {
        if (!Readable(e, 8)) break;
        const char* n = (const char*)e[0];
        if (!n || !Readable(n, 5) || strncmp(n, "gml_", 4) != 0) break;
        g_scripts[n] = (void*)e[1];
    }
    Log("script table: %u entries", (unsigned)g_scripts.size());
    return g_scripts.size() > 1800 && g_scripts.count("gml_Script_InitClasses");
}
// i-th entry of the script table (the index stored in Ability_Data[19]); name optional
void* ScriptByIndex(int i, const char** name) {
    if (i < 0 || i >= 4000) return nullptr;
    auto* e = (uintptr_t*)(g_base + RVA_SCRIPT_TABLE) + 2 * i;
    if (!Readable(e, 8)) return nullptr;
    const char* n = (const char*)e[0];
    if (!n || !Readable(n, 5) || strncmp(n, "gml_", 4) != 0) return nullptr;
    if (name) *name = n;
    return (void*)e[1];
}
void* FindScript(const char* name) {
    auto it = g_scripts.find(name);
    return it == g_scripts.end() ? nullptr : it->second;
}

// ---------------- globals ----------------
void* GlobalInst() {
    void** pp = (void**)(g_base + RVA_GLOBAL_INST);
    return Readable(pp, 4) ? *pp : nullptr;
}
RValue* GlobalSlot(int slot) {
    void* g = GlobalInst();
    if (!g) return nullptr;
    void** vt = *(void***)g;
    return ((GetVarRefFn)vt[1])(g, slot);
}

static void FmtValue(FILE* o, const RValue* v) {
    switch (v->kind & 0xFFFFFF) {
    case VALUE_REAL: fprintf(o, "%.17g", v->real); break;
    case VALUE_STRING:
        if (v->str && Readable(v->str, 4) && v->str->str && Readable(v->str->str, 1)) {
            fputc('"', o);
            for (const char* s = v->str->str; *s; s++) { if (*s == '\n') fputs("\\n", o); else fputc(*s, o); }
            fputc('"', o);
        } else fputs("\"<bad>\"", o);
        break;
    case VALUE_ARRAY: fprintf(o, "<array %p>", (void*)v->arr); break;
    case VALUE_INT32: fprintf(o, "%di", v->i32); break;
    case VALUE_INT64: fprintf(o, "%lldL", (long long)v->i64); break;
    case VALUE_BOOL: fprintf(o, "%s", v->real != 0 ? "true" : "false"); break;
    case VALUE_PTR: fprintf(o, "<ptr %p>", v->ptr); break;
    case VALUE_UNDEFINED: fputs("undefined", o); break;
    default: fprintf(o, "<kind %d>", v->kind); break;
    }
}

void DumpGlobals(const char* tag) {
    std::string path = g_dir + "DredMod\\dump_" + tag + ".txt";
    FILE* o = fopen(path.c_str(), "wb");
    if (!o) return;
    void* g = GlobalInst();
    Log("global inst %p yyvars %p", g, g ? *(void**)((char*)g + 4) : nullptr);
    int count = 0;
    for (int slot = 0; slot < 1800 && g; slot++) {
        RValue* v = GlobalSlot(slot);
        if (!v || !Readable(v, 16)) continue;
        int k = v->kind & 0xFFFFFF;
        if (k == VALUE_UNDEFINED) continue;
        count++;
        if (k != VALUE_ARRAY) { fprintf(o, "G%d = ", slot); FmtValue(o, v); fputc('\n', o); continue; }
        RefArray* a = v->arr;
        if (!a || !Readable(a, sizeof *a)) { fprintf(o, "G%d = <badarray>\n", slot); continue; }
        { int mx = 0; for (int r = 0; r < a->numRows && r < 64000; r++) { ArrayRow* row = &a->rows[r]; if (!Readable(row, 8)) break; if (row->length > mx) mx = row->length; } fprintf(o, "G%d = array rows=%d maxlen=%d\n", slot, a->numRows, mx); }
        for (int r = 0; r < a->numRows && r < 64000; r++) {
            ArrayRow* row = &a->rows[r];
            if (!Readable(row, 8)) break;
            for (int c = 0; c < row->length && c < 32000; c++) {
                RValue* e = &row->arr[c];
                if (!Readable(e, 16)) break;
                if ((e->kind & 0xFFFFFF) == VALUE_UNDEFINED) continue;
                if ((e->kind & 0xFFFFFF) == VALUE_REAL && e->real == 0) continue;
                fprintf(o, "G%d[%d,%d] = ", slot, r, c); FmtValue(o, e); fputc('\n', o);
            }
        }
    }
    fclose(o);
    Log("dumped globals (%s): %d slots -> %s", tag, count, path.c_str());
}

// ---------------- hooks ----------------
#define DECL_HOOK(name) static GmlScript o_##name; \
    static RValue* __cdecl h_##name(void* self, void* other, RValue* res, int argc, RValue** args)

DECL_HOOK(ReplaceClassSlot) {   // research: argument layout (logged once per call, rare: character setup / class change)
    char b[200]; int m = snprintf(b, sizeof b, "CLASSSLOT: ReplaceClassSlot argc %d:", argc);
    for (int i = 0; i < argc && i < 6; i++) m += snprintf(b + m, sizeof b - m, (args[i]->kind & 0xFFFFFF) == VALUE_REAL ? " %g" : " k%d",
        (args[i]->kind & 0xFFFFFF) == VALUE_REAL ? args[i]->real : (double)(args[i]->kind & 0xFFFFFF));
    Log("%s", b);
    return o_ReplaceClassSlot(self, other, res, argc, args);
}
GmlScript ReplaceClassSlotFn() { return o_ReplaceClassSlot; }
DECL_HOOK(SaveSettings) {   // diagnostics: settings.ini is written here (options menu, game end)
    RValue* r = o_SaveSettings(self, other, res, argc, args);
    Log("EXIT: settings saved (SaveSettings)");
    return r;
}
DECL_HOOK(InitClasses) {
    DLog("InitClasses enter");
    RValue* r = o_InitClasses(self, other, res, argc, args);
    DLog("InitClasses leave");
    if (g_helpers) { InjectClasses(); extern void WatchClassRow4(); WatchClassRow4(); }
    return r;
}
DECL_HOOK(LoadLanguageFiles) {
    RValue* r = o_LoadLanguageFiles(self, other, res, argc, args);
    if (g_helpers) { extern void ApplyModTranslations(); ApplyModTranslations(); }
    return r;
}
DECL_HOOK(InitAbilities) {
    RValue* r = o_InitAbilities(self, other, res, argc, args);
    return r;
}
static int g_shakes;
static void LogArgs(const char* tag, int argc, RValue** args) {
    char buf[512]; int n = snprintf(buf, sizeof buf, "%s argc=%d", tag, argc);
    for (int i = 0; i < argc && i < 6 && n < 400; i++) {
        RValue* a = args[i]; int k = a->kind & 0xFFFFFF;
        if (k == VALUE_REAL) n += snprintf(buf + n, sizeof buf - n, " [%g]", a->real);
        else if (k == VALUE_STRING && a->str) n += snprintf(buf + n, sizeof buf - n, " [\"%s\"]", a->str->str);
        else n += snprintf(buf + n, sizeof buf - n, " [k%d]", k);
    }
    Log("%s", buf);
}
extern RValue* InstVar(void* inst, int slot);
// Character creation: the Nanoha class reuses SetUp_Caster (loadout + class slot init), which
// hard-codes Class[slot,0] = 102. When global.PlayerClass is ours, swap 102 -> our id on the
// character instance (captured from LoadOutItem, which SetUp_Caster calls inside with(character)).
extern int NanohaClassId();
static void* s_setupInst; static int s_inSetup;
void* g_playerInst;
static int s_playerId = -1;
static DWORD s_playerSeen;   // GetTickCount of the last time g_playerInst was confirmed
DECL_HOOK(LoadOutItem) {
    if (s_inSetup && !s_setupInst) s_setupInst = self;
    { static int n; if (n++ < 10) LogArgs("WPN: LoadOutItem", argc, args); }
    return o_LoadOutItem(self, other, res, argc, args);
}
static int FixStartClass(void* inst, int from, int to) {
    RValue* v = InstVar(inst, 485);  // Class
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) return 0;
    int n = 0;
    for (int r = 0; r < v->arr->numRows; r++) {
        ArrayRow* row = &v->arr->rows[r];
        { char b[256]; int m = 0; for (int c = 0; c < row->length && c < 12 && m < 200; c++) m += snprintf(b + m, sizeof b - m, " %g", (row->arr[c].kind & 0xFFFFFF) == VALUE_REAL ? row->arr[c].real : -999.0); Log("  Class[%d,*]:%s", r, b); }
        if (row->length > 0 && (row->arr[0].kind & 0xFFFFFF) == VALUE_REAL && row->arr[0].real == from) {
            SetReal(ArrElem(v, r * 32000), to); n++;
        }
    }
    return n;
}
DECL_HOOK(SetUp_Caster) {
    RValue* pc = GlobalSlot(155);  // PlayerClass
    bool ours = pc && (pc->kind & 0xFFFFFF) == VALUE_REAL && (int)pc->real == NanohaClassId() && NanohaClassId() > 0;
    s_inSetup = ours; s_setupInst = nullptr;
    RValue* r = o_SetUp_Caster(self, other, res, argc, args);
    s_inSetup = 0;
    if (ours) {
        int n = s_setupInst ? FixStartClass(s_setupInst, 102, NanohaClassId()) : 0;
        if (s_setupInst) { g_playerInst = s_setupInst; s_playerSeen = GetTickCount(); }
        Log("Nanoha start: character %p, class slots fixed: %d", s_setupInst, n);
        // SetUp_Caster gave the Caster's start stats (INT +2, ENG +1): swap them for ENG +StartENG.
        if (s_setupInst) {
            extern int MgStartEng();
            RValue* eng = InstVar(s_setupInst, 710); RValue* in = InstVar(s_setupInst, 944);
            if (eng && in && (eng->kind & 0xFFFFFF) == VALUE_REAL && (in->kind & 0xFFFFFF) == VALUE_REAL) {
                eng->real += MgStartEng() - 1; in->real -= 2;
                Log("Magical Girl start stats: ENG %g INT %g", eng->real, in->real);
            } else Log("Magical Girl start stats: ENG/INT not real, left as Caster");
        }
        extern void MagicReset(); MagicReset();
    }
    return r;
}
extern bool VfxInit(); extern void VfxBeginScope(); extern int VfxEndScope(const int* objs, const int* sprs, int n, bool log);
extern int NanohaSprite(const char* name);
extern bool IsNanohaAbility(int id); extern bool IsModAbility(int id);
// ShoutIncantation(caster, target, abilityId, rank) runs right before the incantation script.
static double s_shoutCaster = -1; static int s_shoutAbility = -1, s_shoutRank = 1;
DECL_HOOK(ShoutIncantation) {
    if (argc >= 3 && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && (args[2]->kind & 0xFFFFFF) == VALUE_REAL) {
        extern bool AutoCastIntercept(int, int);   // choosing an auto spell / recording a sequence: not cast
        if (AutoCastIntercept((int)args[0]->real, (int)args[2]->real)) { if (res) { res->kind = VALUE_REAL; res->real = 0; } return res; }
        s_shoutCaster = args[0]->real; s_shoutAbility = (int)args[2]->real;
        s_shoutRank = (argc >= 4 && (args[3]->kind & 0xFFFFFF) == VALUE_REAL) ? (int)args[3]->real : 1;
    }
    return o_ShoutIncantation(self, other, res, argc, args);
}
void DebugArmCast(double caster, int ability) { s_shoutCaster = caster; s_shoutAbility = ability; s_shoutRank = 2; }
// The mod spell being cast right now (set by ShoutIncantation for this caster), or -1.
static int TakeCast(int argc, RValue** args, int* rank) {
    int ab = (argc >= 1 && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && args[0]->real == s_shoutCaster && IsModAbility(s_shoutAbility)) ? s_shoutAbility : -1;
    *rank = s_shoutRank;
    s_shoutCaster = -1; s_shoutAbility = -1; s_shoutRank = 1;
    return ab;
}
void* PlayerInst();
int TakeModCast(int argc, RValue** args, int* rank) { return TakeCast(argc, args, rank); }
extern int SpellCasts(int id, int rank), SpellTint(int id); extern void OnSpellCast(int id);
extern int VfxScopeSize(); extern void VfxShiftSince(int from, float dx, float dy); extern int VfxEndScopeTint(int blend);
// Multi-cast must cost one cast: every vanilla incantation calls ExpendEnergy (its result is the spell's
// power) and AddFlux. Repeats replay the first ExpendEnergy result and skip AddFlux.
static int s_mcPhase;   // 0 off, 1 first cast (capture), 2 repeats (replay)
static RValue s_mcEnergy; static bool s_mcHave;
static int s_mcReal, s_mcReplayed, s_mcFluxSkipped;   // debug counters per cast
static bool s_inModCast; static double s_lastExpend = -1;
static double s_hookDrop, s_staffDue, s_lastE = -1;   // staff energy that leaves the pool after ExpendEnergy
// every player step: energy lost outside ExpendEnergy while a staff still owes some counts as staff energy (half)
void StaffEnergyTick(void* pl) {
    RValue* ev = InstVar(pl, 698); if (!ev || (ev->kind & 0xFFFFFF) != VALUE_REAL) return;
    double e = ev->real, lost = s_lastE >= 0 ? s_lastE - e - s_hookDrop : 0;
    s_lastE = e; s_hookDrop = 0;
    if (lost > 0 && s_staffDue > 0) { double t = lost < s_staffDue ? lost : s_staffDue; s_staffDue -= t; extern void MagicOnEnergySpent(double); MagicOnEnergySpent(t * 0.5); }
    if (s_staffDue > 0) s_staffDue *= 0.995;   // nothing ever drained: forget it slowly
}
DECL_HOOK(ExpendEnergy) {
    if (s_mcPhase == 2 && s_mcHave && res) { s_mcReplayed++; res->kind = VALUE_REAL; res->real = s_mcEnergy.real; return res; }
    s_mcReal++;
    { static int n; if (n < 12) { n++; char b[256]; int o = 0;
        for (int i = 0; i < argc && i < 4; i++) { int k = args[i]->kind & 0xFFFFFF;
            o += snprintf(b + o, sizeof b - o, " [%d k%d %s]", i, k, k == VALUE_REAL ? std::to_string(args[i]->real).c_str() : k == VALUE_STRING && args[i]->str ? args[i]->str->str : "?"); }
        DLog("EXPEND argc %d:%s", argc, b); } }
    void* pl = PlayerInst(); RValue* ev = pl ? InstVar(pl, 698) : nullptr;
    double e0 = (ev && (ev->kind & 0xFFFFFF) == VALUE_REAL) ? ev->real : -1;
    // staffs call ExpendEnergy(caster, amount) (2 arguments, spells pass 3): their energy counts half
    bool staff = argc == 2 && pl;   // the caster argument may be the staff attack, not the player: measured on the player
    double want = staff && (args[1]->kind & 0xFFFFFF) == VALUE_REAL ? args[1]->real : 0;
    RValue rhCap = {}; RValue* rhArgs[16]; RValue** callArgs = args;
    extern bool g_inArcaneRH;
    if (g_inArcaneRH && argc >= 2 && (args[1]->kind & 0xFFFFFF) == VALUE_REAL && pl) {
        RValue* em = InstVar(pl, 705);
        double cap = (em && (em->kind & 0xFFFFFF) == VALUE_REAL && em->real > 0) ? em->real * 0.10 : 10.0;
        if (cap < 5.0) cap = 5.0;
        if (args[1]->real > cap) {
            rhCap = *args[1]; rhCap.real = cap;
            int n = argc < 16 ? argc : 16;
            for (int i = 0; i < n; i++) rhArgs[i] = args[i];
            rhArgs[1] = &rhCap; callArgs = rhArgs;
            DLog("WPN: Raising Heart arcane cost capped %.1f -> %.1f", args[1]->real, cap);
            want = cap;
        }
    }
    RValue* r = o_ExpendEnergy(self, other, res, argc, callArgs);
    ev = pl ? InstVar(pl, 698) : nullptr;
    double drop = (e0 >= 0 && ev && (ev->kind & 0xFFFFFF) == VALUE_REAL && ev->real < e0) ? e0 - ev->real : 0;
    s_hookDrop += drop;
    if (drop > 0 && !staff) {   // Exceed Jacket (+30%), Rose Bow: Pierce (+50% on Arrow of Light 306)
        extern double AdvEnergyCostMul(); extern bool KitToggleOn(int); extern int g_curCastAb;
        double mul = AdvEnergyCostMul();
        if (g_curCastAb == 306 && KitToggleOn(347)) mul *= 1.5;
        if (mul > 1 && ev && (ev->kind & 0xFFFFFF) == VALUE_REAL) { double x = drop * (mul - 1); if (x > ev->real) x = ev->real; ev->real -= x; drop += x; s_hookDrop += x; }
    }
    if (drop > 0 && !staff) { extern void MagicOnEnergySpent(double); MagicOnEnergySpent(drop); }
    // staffs: what they take counts in full; what they wanted beyond the pool (cast anyway) counts too (config.ini)
    if (staff && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[0]->real == s_playerId) { extern void MagicOnStaffEnergy(double, double); MagicOnStaffEnergy(drop, want - drop); }
    if (staff) { static int n; if (n < 6) { n++; DLog("STAFF: ExpendEnergy %.2f, drained now %.2f, due %.2f", want, drop, s_staffDue); } }
    if (s_inModCast && r && (r->kind & 0xFFFFFF) == VALUE_REAL) s_lastExpend = r->real;
    if (s_mcPhase == 1 && r && (r->kind & 0xFFFFFF) == VALUE_REAL) { s_mcEnergy.real = r->real; s_mcHave = true; }
    return r;
}
DECL_HOOK(AddFlux) {
    if (s_mcPhase == 2 && res) { s_mcFluxSkipped++; res->kind = VALUE_REAL; res->real = 0; return res; }
    return o_AddFlux(self, other, res, argc, args);
}
// Runs the vanilla incantation for one of our spells: repeated for multi-cast spells (later copies fanned
// out a few pixels), then Nanoha's projectiles get her sprites and everyone else's get their colour.
// Witch / half-witch form: extra casts, a swapped or additional vanilla incantation and a dark colour.
static GmlScript OrigByName(const char* name);
extern int SpellFormCasts(int id, int form), SpellFormTint(int id, int form);
extern const char* SpellFormSwap(int id, int form); extern const char* SpellFormExtra(int id, int form);
extern int VfxScopeObj(int i); extern void* VfxScopeInst(int i); extern int InstanceExists(int id);
extern int g_beamHitsMul; extern double g_beamScaleMul;
enum { OBJ_MISSILE = 144, OBJ_BEAM = 191, V_FOLLOW = 778, V_DIRECTION = 633, V_AIMX = 249, V_AIMY = 250, V_DAMAGEAMT = 596 };
// Divine Shooter spheres: Divine Buster rank 2 fires an extra beam from each one. The spheres usually hit
// and vanish within a few frames, so their positions are tracked every frame and the last known position
// stays usable for a few seconds after the Divine Shooter cast.
struct Sphere { int id; void* inst; float x, y; bool alive; };
static Sphere s_spheres[16]; static int s_nSpheres; static DWORD s_spheresAt;
static const DWORD kSphereWindowMs = 5000;
static void RememberSpheres(int from) {
    s_nSpheres = 0; s_spheresAt = GetTickCount();
    for (int i = from; i < VfxScopeSize() && s_nSpheres < 16; i++)
        if (VfxScopeObj(i) == OBJ_MISSILE) { void* in = VfxScopeInst(i);
            s_spheres[s_nSpheres++] = {*(int*)((char*)in + 0x78), in, *(float*)((char*)in + 0xB4), *(float*)((char*)in + 0xB8), true}; }
    DLog("SPHERES: remembered %d", s_nSpheres);
}
void SpheresTick() {   // every frame: follow the living spheres
    for (int k = 0; k < s_nSpheres; k++) {
        Sphere& s = s_spheres[k];
        if (!s.alive) continue;
        if (InstanceExists(s.id) != 1) { s.alive = false; continue; }
        s.x = *(float*)((char*)s.inst + 0xB4); s.y = *(float*)((char*)s.inst + 0xB8);
    }
}
static void SetReal(void* inst, int slot, double v) { RValue* r = InstVar(inst, slot); if (r) { r->kind = VALUE_REAL; r->real = v; } }
static double GetRealVar(void* inst, int slot, double def) { RValue* r = InstVar(inst, slot); return (r && (r->kind & 0xFFFFFF) == VALUE_REAL) ? r->real : def; }
// one extra beam per sphere (living, or where it last was), aimed where the main beam aims, damage x SphereBeamScale
static int BeamsFromSpheres(GmlScript beam, void* self, void* other, RValue* res, int argc, RValue** args, int mainFrom) {
    if (!s_nSpheres || GetTickCount() - s_spheresAt > kSphereWindowMs) return 0;
    SpheresTick();
    double ax = 0, ay = 0; bool aim = false;
    for (int i = mainFrom; i < VfxScopeSize(); i++)
        if (VfxScopeObj(i) == OBJ_BEAM) { void* b = VfxScopeInst(i); ax = GetRealVar(b, V_AIMX, 0); ay = GetRealVar(b, V_AIMY, 0); aim = true; break; }
    if (!aim) { DLog("SPHERES: main beam not found in scope (%d objs)", VfxScopeSize()); return 0; }
    int made = 0;
    for (int k = 0; k < s_nSpheres && made < 4; k++) {
        float sx = s_spheres[k].x, sy = s_spheres[k].y;
        int from = VfxScopeSize();
        s_mcPhase = 2;   // no second energy payment
        beam(self, other, res, argc, args);
        s_mcPhase = 0;
        for (int i = from; i < VfxScopeSize(); i++) {
            if (VfxScopeObj(i) != OBJ_BEAM) continue;
            void* b = VfxScopeInst(i);
            // anchored where the sphere is now (no owner: -4 = noone). Following the missile itself makes
            // EnergyBeam Step read beam variables the missile does not have ("REAL argument is unset").
            SetReal(b, V_FOLLOW, -4);
            double dir = atan2(-(ay - sy), ax - sx) * 180.0 / 3.14159265358979;   // GameMaker: y axis down
            if (dir < 0) dir += 360;
            SetReal(b, V_DIRECTION, dir);
            static double scale = -1;
            if (scale < 0) { char t[32]; GetPrivateProfileStringA("DivineBuster", "SphereBeamScale", "0.35", t, sizeof t, (g_modDir + "config.ini").c_str());
                scale = atof(t); if (!(scale >= 0 && scale <= 2)) scale = 0.35; }
            SetReal(b, V_DAMAGEAMT, GetRealVar(b, V_DAMAGEAMT, 0) * scale);
            *(float*)((char*)b + 0xB4) = sx; *(float*)((char*)b + 0xB8) = sy;
            made++;
        }
    }
    s_nSpheres = 0;   // one Divine Buster uses them up
    return made;
}
extern int g_curCastAb;
static bool s_sbRelease;   // Starlight Breaker: the delayed beam is being released (no second cooldown / charge)
static RValue* ModCast(GmlScript orig, const char* name, const int* objs, int nobj, void* self, void* other, RValue* res, int argc, RValue** args) {
    int rank, ab = TakeCast(argc, args, &rank);
    if (ab < 0) return orig(self, other, res, argc, args);
    extern int MagicForm();
    void* pl = PlayerInst();
    bool byPlayer = pl && argc >= 1 && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[0]->real == *(int*)((char*)pl + 0x78);
    extern bool MgCooldownTake(int ab);
    if (byPlayer && !s_sbRelease && !MgCooldownTake(ab)) { if (res) { res->kind = VALUE_REAL; res->real = 0; } return res; }
    int form = byPlayer ? MagicForm() : 0;
    extern int AdvExtraCastsAll(int), AdvBeamHitsMul(int);
    int casts = SpellCasts(ab, rank) + SpellFormCasts(ab, form) + (byPlayer ? AdvExtraCastsAll(ab) : 0);
    GmlScript run = orig;
    if (const char* sw = SpellFormSwap(ab, form)) { if (GmlScript g = OrigByName(sw)) run = g; }
    g_beamHitsMul = ((ab == 195 && form == 1) ? 2 : 1) * (byPlayer ? AdvBeamHitsMul(ab) : 1); g_beamScaleMul = (ab == 195 && form) ? (form == 1 ? 1.5 : 1.2) : 1;
    // Starlight Breaker: 2 s of gathering magic, then the beam (10 hits)
    if (ab == 196 && byPlayer && !s_sbRelease) {
        extern void FxCast(int, int, int); FxCast(196, form, rank); SfxCast(196);
        double av[6]; int n = argc < 6 ? argc : 6; bool ok = true;
        for (int k = 0; k < n; k++) { if ((args[k]->kind & 0xFFFFFF) != VALUE_REAL) ok = false; else av[k] = args[k]->real; }
        if (ok) {
            extern void MgLater(int, void*, std::function<void(void*)>); extern int KitStarlightCharge(int);
            int chf = KitStarlightCharge(120);   // Magic Gathering: residual magic shortens the gathering
            MgLater(chf, pl, [orig, av, n, rank](void* c) {
                RValue a[6] = {}, rr = {}; RValue* aa[6];
                for (int k = 0; k < n; k++) { a[k].kind = VALUE_REAL; a[k].real = av[k]; aa[k] = &a[k]; }
                // re-enter through the armed cast path so the beam gets Nanoha's look and the hit count
                s_shoutCaster = av[0]; s_shoutAbility = 196; s_shoutRank = rank;
                static const int beamObjs[] = {191};
                s_sbRelease = true; ModCast(orig, "Incantation_EnergyBeam", beamObjs, 1, c, c, &rr, n, aa); s_sbRelease = false;
            });
            { extern void StatusApply(int, void*, void*, int, double); StatusApply(10, pl, pl, chf, 0); }   // ST_CHARGE: HUD buff
            DLog("SPELL: Starlight Breaker charging");
            if (res) { res->kind = VALUE_REAL; res->real = 0; }
            return res;
        }
    }
    if (ab == 196) { g_beamHitsMul = 2; g_beamScaleMul = 2.0; }
    if (ab == 322) { g_beamHitsMul = rank >= 2 ? 3 : 2; g_beamScaleMul = 1.6; }   // Arrow of Salvation
    if (ab == 331) { g_beamScaleMul = 0.7; }                                     // Guillotine Rail: thin
    VfxBeginScope();
    g_curCastAb = ab;
    RValue* r = nullptr;
    s_mcHave = false; s_mcReal = s_mcReplayed = s_mcFluxSkipped = 0; s_lastExpend = -1; s_inModCast = true;
    double argPower = (argc > 3 && args[3] && (args[3]->kind & 0xFFFFFF) == VALUE_REAL) ? args[3]->real : -1;
    // later volleys follow 8 frames apart (cast spacing) when the arguments can be copied (all numbers)
    bool canDelay = byPlayer && argc <= 6;
    for (int i = 0; i < argc && canDelay; i++) if ((args[i]->kind & 0xFFFFFF) != VALUE_REAL) canDelay = false;
    for (int i = 0; i < casts; i++) {
        if (i > 0 && canDelay && s_mcHave) {
            double av[6]; for (int k = 0; k < argc; k++) av[k] = args[k]->real;
            int n = argc, ii = i; double energy = s_mcEnergy.real; bool nan = IsNanohaAbility(ab);
            int tintv = SpellFormTint(ab, form); if (tintv == -2) tintv = SpellTint(ab);
            std::string nm = name;
            extern void MgLater(int, void*, std::function<void(void*)>);
            int abv = ab;
            MgLater(8 * i, pl, [run, av, n, ii, energy, nan, tintv, nm, objs, nobj, abv](void* c) {
                RValue a[6] = {}, rr = {}; RValue* aa[6];
                for (int k = 0; k < n; k++) { a[k].kind = VALUE_REAL; a[k].real = av[k]; aa[k] = &a[k]; }
                VfxBeginScope();
                s_mcEnergy.real = energy; s_mcHave = true; s_mcPhase = 2; s_inModCast = true; g_curCastAb = abv;
                run(c, c, &rr, n, aa);
                s_mcPhase = 0; s_inModCast = false; g_curCastAb = -1;
                VfxShiftSince(0, 0, (float)((ii & 1) ? 6 * ((ii + 1) / 2) : -6 * (ii / 2)));
                if (nan) {
                    int sprs[4]; std::string n0 = nm + "_0", n1 = nm + "_1";
                    for (int k = 0; k < nobj && k < 4; k++) sprs[k] = NanohaSprite(k == 0 ? n0.c_str() : n1.c_str());
                    VfxEndScope(objs, sprs, nobj < 4 ? nobj : 4, false);
                } else VfxEndScopeTint(tintv);
            });
            continue;
        }
        int from = VfxScopeSize();
        s_mcPhase = casts > 1 ? (i == 0 ? 1 : 2) : 0;
        r = run(self, other, res, argc, args);
        s_mcPhase = 0;
        if (i > 0) VfxShiftSince(from, 0, (float)((i & 1) ? 6 * ((i + 1) / 2) : -6 * (i / 2)));
    }
    // Witch Divine Buster: three dark beams in a fan
    if (ab == 195 && form == 1) {
        // aim: the main beam's aim point, else the target, else straight ahead
        double dir0 = -1, cx = *(float*)((char*)pl + 0xB4), cy = *(float*)((char*)pl + 0xB8), ax = 0, ay = 0;
        for (int i = 0; i < VfxScopeSize(); i++) if (VfxScopeObj(i) == OBJ_BEAM) {
            void* b = VfxScopeInst(i); ax = GetRealVar(b, V_AIMX, -1e9); ay = GetRealVar(b, V_AIMY, -1e9); break; }
        if (ax < -1e8 && argc > 1 && (args[1]->kind & 0xFFFFFF) == VALUE_REAL) {
            extern void* WorldInst(int); void* t = WorldInst((int)args[1]->real);
            if (t) { ax = *(float*)((char*)t + 0xB4); ay = *(float*)((char*)t + 0xB8); }
        }
        if (ax > -1e8 && (ax != cx || ay != cy)) dir0 = fmod(atan2(-(ay - cy), ax - cx) * 180.0 / 3.14159265358979 + 360, 360);
        double dist = ax > -1e8 ? hypot(ax - cx, ay - cy) : 0;
        if (dir0 >= 0) for (int k = 0; k < 2; k++) {
            int from = VfxScopeSize();
            s_mcPhase = 2; run(self, other, res, argc, args); s_mcPhase = 0;
            double d = fmod(dir0 + (k ? 18 : -18) + 360, 360), rad = d * 3.14159265358979 / 180;
            for (int i = from; i < VfxScopeSize(); i++) if (VfxScopeObj(i) == OBJ_BEAM) {
                void* b = VfxScopeInst(i);
                SetReal(b, V_FOLLOW, -4); SetReal(b, V_DIRECTION, d);
                SetReal(b, V_AIMX, cx + cos(rad) * dist); SetReal(b, V_AIMY, cy - sin(rad) * dist);
            }
        }
        DLog("SPELL: witch buster fan around %.0f deg", dir0);
    }
    int beams = 0;
    if (ab == 194) RememberSpheres(0);
    if (ab == 195 && rank >= 2) beams = BeamsFromSpheres(orig, self, other, res, argc, args, 0);
    // cast burst: a shockwave ring and a few sparkles around the caster, coloured with the spell (inside the scope)
    extern bool FxActive(); extern void FxCast(int, int, int);
    if (byPlayer && FxActive()) FxCast(ab, form, rank);   // our own magic circles (fx.cpp)
    else if (byPlayer) {   // fallback: vanilla shockwave ring + sparkles
        extern int AssetIndex(const char*); extern int InstanceCreate(void*, double, double, int);
        static int oRing = -2, oSpark = -2;
        if (oRing == -2) { oRing = AssetIndex("ShockwaveCircle"); oSpark = AssetIndex("Sparkle"); DLog("VFX: burst objects ring %d sparkle %d", oRing, oSpark); }
        float px = *(float*)((char*)pl + 0xB4), py = *(float*)((char*)pl + 0xB8);
        if (oRing >= 0) InstanceCreate(pl, px, py, oRing);
        for (int k = 0; oSpark >= 0 && k < 4 + 2 * form; k++) InstanceCreate(pl, px + (rand() % 25) - 12, py + (rand() % 25) - 12, oSpark);
    }
    int tint = SpellFormTint(ab, form);
    if (IsNanohaAbility(ab)) {
        int sprs[4]; std::string n0 = std::string(name) + "_0", n1 = std::string(name) + "_1";
        for (int i = 0; i < nobj && i < 4; i++) sprs[i] = NanohaSprite(i == 0 ? n0.c_str() : n1.c_str());
        if (tint >= 0) for (int i = 0; i < VfxScopeSize(); i++) *(int*)((char*)VfxScopeInst(i) + 0xA8) = tint;
        VfxEndScope(objs, sprs, nobj < 4 ? nobj : 4, true);
    } else {
        int t = VfxEndScopeTint(tint == -2 ? SpellTint(ab) : tint);
        DLog("SPELL: %d %s rank %d x%d form %d, tinted %d, ExpendEnergy real %d / replayed %d, AddFlux skipped %d (power %.2f)",
             ab, name, rank, casts, form, t, s_mcReal, s_mcReplayed, s_mcFluxSkipped, s_mcHave ? s_mcEnergy.real : -1.0);
    }
    // extra spell of the witch form: cast after the scope (vanilla colours, plain instance handling)
    extern int g_noFormExtra;
    if (const char* ex = g_noFormExtra ? nullptr : SpellFormExtra(ab, form)) {
        if (GmlScript g = OrigByName(ex)) {
            // the extra spell centres on the caster (an aura that follows a dying target breaks GetSpeed)
            RValue tgt = *args[1]; tgt.kind = VALUE_REAL; tgt.real = args[0]->real;
            RValue* a2[8]; int n = argc < 8 ? argc : 8;
            for (int i = 0; i < n; i++) a2[i] = args[i];
            if (n > 1 && strcmp(ex, "Incantation_Spark") != 0) a2[1] = &tgt;
            RValue exRes = {}; g(self, other, &exRes, n, a2);
        }
    }
    // rank-2 bonus incantation (vanilla script, called unhooked)
    extern const char* SpellRankBonus(int, int, bool*);
    bool bonusSelf = false;
    if (const char* bn = SpellRankBonus(ab, rank, &bonusSelf)) {
        GmlScript g = OrigByName(bn);
        if (!g) g = (GmlScript)FindScript((std::string("gml_Script_") + bn).c_str());
        if (g && argc >= 4) {
            RValue tgt = *args[1]; if (bonusSelf) { tgt.kind = VALUE_REAL; tgt.real = args[0]->real; }
            RValue* a2[8]; int n = argc < 8 ? argc : 8;
            for (int i = 0; i < n; i++) a2[i] = args[i];
            a2[1] = &tgt;
            RValue bRes = {}; g(self, other, &bRes, n, a2);
            DLog("SPELL: %d rank-2 bonus %s", ab, bn);
        }
    }
    {   // statuses of the vanilla-based spells
        extern void StatusApply(int, void*, void*, int, double); extern void* WorldInst(int);
        if (ab == 313 && byPlayer) StatusApply(7, pl, pl, 180, 0);                            // Sonic Move -> Sonic 3 s
        if (ab == 307) {                                                                      // Light of Hope -> blessing
            void* t = argc > 1 && (args[1]->kind & 0xFFFFFF) == VALUE_REAL ? WorldInst((int)args[1]->real) : nullptr;
            extern bool IsEnemy(void*);
            if (!t || IsEnemy(t)) t = pl;
            if (t) StatusApply(5, t, pl, (rank >= 2 ? 15 : 8) * 60, 0.03);
        }
    }
    g_curCastAb = -1;
    g_beamHitsMul = 1; g_beamScaleMul = 1;
    s_inModCast = false;
    DLog("SPELL: %d argc %d, power arg %.2f, ExpendEnergy -> %.2f, form %d, sphere beams %d", ab, argc, argPower, s_lastExpend, form, beams);
    if (ab == 196) SfxPlay("starlight_fire", 1.0); else SfxCast(ab);   // vanilla-based spells: our sound (the vanilla one is muted, PlaySound hook)
    OnSpellCast(ab);
    return r;
}
// our spells have their own sounds (sfx.cpp): the vanilla incantation underneath stays silent
int g_muteVanillaSounds;   // autotest / research: count of muted calls
DECL_HOOK(PlaySound) {
    if (s_inModCast && g_curCastAb >= 0) { g_muteVanillaSounds++; if (res) { res->kind = VALUE_REAL; res->real = -1; } return res; }
    return o_PlaySound(self, other, res, argc, args);
}
DECL_HOOK(PlaySoundAt) {
    if (s_inModCast && g_curCastAb >= 0) { g_muteVanillaSounds++; if (res) { res->kind = VALUE_REAL; res->real = -1; } return res; }
    return o_PlaySoundAt(self, other, res, argc, args);
}
#define SPELL_HOOK(name, ...) DECL_HOOK(name) { static const int objs[] = {__VA_ARGS__}; \
    return ModCast(o_##name, #name, objs, (int)(sizeof objs / sizeof *objs), self, other, res, argc, args); }
SPELL_HOOK(Incantation_EnergyMissile, 144)
SPELL_HOOK(Incantation_EnergyBeam, 191)
SPELL_HOOK(Incantation_Barrier, -1)
SPELL_HOOK(Incantation_EnergyBolt, -1)
SPELL_HOOK(Incantation_Arrows, -1)
SPELL_HOOK(Incantation_Cure, -1)
SPELL_HOOK(Incantation_UltimateRestore, -1)
SPELL_HOOK(Incantation_Pause, -1)
SPELL_HOOK(Incantation_FireBomb, -1)
SPELL_HOOK(Incantation_Unwind, -1)
SPELL_HOOK(Incantation_Spark, -1)
SPELL_HOOK(Incantation_WindDash, -1)
SPELL_HOOK(Incantation_VileAura, -1)
SPELL_HOOK(Incantation_PoisonOrb, -1)
SPELL_HOOK(Incantation_SoulStealer, -1)
SPELL_HOOK(Incantation_AcidFang, -1)
static GmlScript OrigByName(const char* n) {
#define O(x) if (!strcmp(n, #x)) return o_##x;
    O(Incantation_EnergyMissile) O(Incantation_EnergyBeam) O(Incantation_Barrier) O(Incantation_EnergyBolt) O(Incantation_Arrows)
    O(Incantation_Cure) O(Incantation_UltimateRestore) O(Incantation_Pause) O(Incantation_FireBomb) O(Incantation_Unwind)
    O(Incantation_Spark) O(Incantation_WindDash) O(Incantation_VileAura) O(Incantation_PoisonOrb) O(Incantation_SoulStealer) O(Incantation_AcidFang)
#undef O
    return nullptr;
}
extern int g_beamDamageCalls, g_inOurBeam; extern bool BeamInit();
// EligableForClass(characterId, classId, 1, 0) -> -1 owned, 0 no, 1 yes.
// Witch / Half-Witch: need at least one magical-girl branch, and are mutually exclusive.
extern int WitchClassId(), HalfWitchClassId(); extern bool IsMagicalGirlBranch(int id);
extern void* g_playerInst;
static void ClassesOf(void* inst, bool* has, int n) {
    RValue* v = inst ? InstVar(inst, 485) : nullptr;   // Class[r] = [classId, rank1, rank2, rank3]
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) return;
    for (int r = 0; r < v->arr->numRows; r++) {
        ArrayRow* row = &v->arr->rows[r];
        if (row->length > 0 && (row->arr[0].kind & 0xFFFFFF) == VALUE_REAL) {
            int id = (int)row->arr[0].real;
            if (id >= 0 && id < n) has[id] = true;
        }
    }
}
// rank the player has in ability slot `slot` (0..2) of class id (0 = not learned / no such class)
int PlayerClassSlotRank(int id, int slot) {
    void* p = PlayerInst();
    RValue* v = p ? InstVar(p, 485) : nullptr;
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) return 0;
    for (int r = 0; r < v->arr->numRows; r++) {
        ArrayRow* row = &v->arr->rows[r];
        if (row->length > slot + 1 && (row->arr[0].kind & 0xFFFFFF) == VALUE_REAL && (int)row->arr[0].real == id &&
            (row->arr[slot + 1].kind & 0xFFFFFF) == VALUE_REAL) return (int)row->arr[slot + 1].real;
    }
    return 0;
}
bool PlayerOwnsClass(int id) {
    void* p = PlayerInst();
    if (!p || id <= 0 || id >= 192) return false;
    bool has[192] = {}; ClassesOf(p, has, 192);
    return has[id];
}
// The player character = the Character instance that owns the Magical Girl class.
// Refreshed from Character Step every frame, so it also works after loading a save (SetUp_Caster
// does not run then). A pointer not refreshed for 500ms is treated as gone (destroyed / reloaded).
typedef void (__cdecl* CharEventFn)(void* self, void* other);
static CharEventFn o_CharStep, o_CharCreate;
// new characters are known to the spells at once (not only after their first Step)
static void __cdecl h_CharCreate(void* self, void* other) { o_CharCreate(self, other); extern void WorldNote(void*); if (self) WorldNote(self); }
static void __cdecl h_CharStep(void* self, void* other) {
    { extern void WpnCheckTable(); WpnCheckTable(); }   // a loaded state brings the save's item table
    { extern void WpnInput(void*); WpnInput(self); }      // the attack button, before the player's own step uses (and clears) it
    o_CharStep(self, other);
    { extern void WorldNote(void*); WorldNote(self); }
    int mg = NanohaClassId();
    if (!self || mg <= 0 || mg >= 192) return;
    bool has[192] = {};
    ClassesOf(self, has, 192);
    {   // the player character, whatever its race and classes (AI 1; the others are 2): looks and bound keys (girl.cpp)
        RValue* ai = InstVar(self, 240);
        if (ai && (ai->kind & 0xFFFFFF) == VALUE_REAL && ai->real == 1) {
            if (!has[mg]) { g_playerInst = self; s_playerId = *(int*)((char*)self + 0x78); s_playerSeen = GetTickCount(); }
            extern void GirlPlayerStep(void*); GirlPlayerStep(self);
            extern void SpireTick(void*); SpireTick(self);
        }
    }
    if (has[mg]) { { extern void GirlRepair(void*); GirlRepair(self); }   // cheap: returns unless race is 0
        g_playerInst = self; s_playerId = *(int*)((char*)self + 0x78); s_playerSeen = GetTickCount(); extern void SpellsPlayerStep(); SpellsPlayerStep(); StaffEnergyTick(self); { extern void AdvTick(void*); extern void AdvDescTick(); AdvTick(self); AdvDescTick(); } extern void FxTick(); FxTick();
        extern void WorldFrame(); WorldFrame(); extern void StatusTick(); StatusTick(); extern void MgSpellsTick(); MgSpellsTick(); extern void FamiliarTick(); FamiliarTick(); }
}
// The pointer can outlive the instance (new floor, death, load): before using it, check that the id read when
// the instance was last seen alive still exists (instance_exists, re-checked at most once per ~frame).

void* PlayerInst() {
    if (!g_playerInst || GetTickCount() - s_playerSeen > 200) return nullptr;
    static DWORD checked; static bool ok;
    DWORD now = GetTickCount();
    if (now != checked) {
        checked = now;
        // the runner's own list of live instances must hold this very pointer under that id (an instance being
        // destroyed, or a pointer reused after a floor change, made a variable read abort the game)
        extern void* FindInstance(int id); extern int InstanceExists(int id); extern int ForInstances(int, void (*)(void*, void*), void*);
        static int iterOk = 0;
        if (iterOk == 0) iterOk = ForInstances(-12345, [](void*, void*) {}, nullptr) >= 0 ? 1 : -1;
        if (iterOk > 0) ok = FindInstance(s_playerId) == g_playerInst;
        else { int e = InstanceExists(s_playerId); ok = e == 1 || e == -1; }
        if (!ok) g_playerInst = nullptr;
    }
    // the check above is cached for a tick (~16 ms): the player can be destroyed (killed) later in the same frame,
    // and reading a variable of a destroyed instance from a Draw GUI event aborted the game. Its marked /
    // deactivated flags are set at once, so look at them on every call.
    if (ok && g_playerInst && (*((unsigned char*)g_playerInst + 0x68) || *((unsigned char*)g_playerInst + 0x69))) { ok = false; g_playerInst = nullptr; }
    return ok ? g_playerInst : nullptr;
}
DECL_HOOK(EligableForClass) {
    RValue* r = o_EligableForClass(self, other, res, argc, args);
    if (!r || (r->kind & 0xFFFFFF) != VALUE_REAL || argc < 2 || (args[1]->kind & 0xFFFFFF) != VALUE_REAL) return r;
    { extern bool IsCompanionClass(int); if (IsCompanionClass((int)args[1]->real) && r->real == 1) { r->real = 0; return r; } }   // companions come with their class
    int cls = (int)args[1]->real, w = WitchClassId(), hw = HalfWitchClassId();
    extern int ModClassId(int);
    int um = ModClassId(0), dh = ModClassId(1), kg = ModClassId(2), hl = ModClassId(3), okv = ModClassId(11), env = ModClassId(12);
    bool ours = cls > 0 && (cls == w || cls == hw || cls == um || cls == dh || cls == kg || cls == hl || cls == okv || cls == env);
    if (r->real == 1 && ours) {
        void* p = PlayerInst();
        bool ok = false;
        if (p && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && *(int*)((char*)p + 0x78) == (int)args[0]->real) {
            bool has[192] = {};
            ClassesOf(p, has, 192);
            auto own = [&](int c) { return c > 0 && c < 192 && has[c]; };
            bool branch = false;
            for (int i = 0; i < 192; i++) if (has[i] && IsMagicalGirlBranch(i)) branch = true;
            bool pure = own(um) || own(dh) || own(env);   // Ultimate Madoka / Devil Homura / Envoy Sayaka
            bool fallen = own(w) || own(hw);              // Witch / Half-Witch
            if (cls == w) ok = branch && !own(hw) && !pure;
            else if (cls == hw) ok = branch && !own(w) && !pure;
            else if (cls == um || cls == dh || cls == env) ok = !fallen;
            else if (cls == kg || cls == hl || cls == okv) ok = own(w);   // Witch of Salvation / Nutcracker / Mermaid: need Witch
        }
        if (!ok) r->real = 0;
    }
    extern bool ModClassActive(int); static int n; if (n < 80 && ModClassActive(cls)) { n++; DLog("Eligable(class %d) -> %g", cls, r->real); }
    return r;
}
// Instances created by our spells (projectiles, beams): their hits get the ENG spell-power bonus.
// Damage's source argument is the projectile id (real) or "id:n" (beams).
static int s_spellIds[256]; static int s_spellIdPos;
int g_curCastAb = -1;   // mod ability whose incantation is running (tags the instances / hits it makes)
static int s_spellAb[256];
void NoteSpellInstance(int id) { s_spellAb[s_spellIdPos & 255] = g_curCastAb; s_spellIds[s_spellIdPos++ & 255] = id; }
static int SpellSourceAbility(const RValue* v) {
    int id = -1;
    if ((v->kind & 0xFFFFFF) == VALUE_REAL) id = (int)v->real;
    else if ((v->kind & 0xFFFFFF) == VALUE_STRING && v->str && v->str->str && v->str->str[0] >= '0' && v->str->str[0] <= '9') id = atoi(v->str->str);
    if (id <= 0) return -1;
    for (int i = 0; i < 256; i++) if (s_spellIds[i] == id) return s_spellAb[i];
    return -1;
}
bool WpnIsPlayerArrow(int id);
static bool IsSpellSource(const RValue* v) {
    int id = -1;
    if ((v->kind & 0xFFFFFF) == VALUE_REAL) id = (int)v->real;
    else if ((v->kind & 0xFFFFFF) == VALUE_STRING && v->str && v->str->str && v->str->str[0] >= '0' && v->str->str[0] <= '9') id = atoi(v->str->str);
    if (id <= 0) return false;
    for (int i = 0; i < 256; i++) if (s_spellIds[i] == id) return true;
    return false;
}
// Vanilla projectiles like Arrow (Incantation_Arrows / 306) pass a hit-dedup counter in args[4] instead of their
// own instance id, so also check `self` (the projectile calling Damage) against the recorded spell instances.
static int SpellInstAbility(void* inst) {
    if (!inst) return -1;
    int id = *(int*)((char*)inst + 0x78);
    if (id <= 0) return -1;
    for (int i = 0; i < 256; i++) if (s_spellIds[i] == id) return s_spellAb[i];
    return -1;
}
static bool IsSpellInst(void* inst) {
    if (!inst) return false;
    int id = *(int*)((char*)inst + 0x78);
    if (id <= 0) return false;
    for (int i = 0; i < 256; i++) if (s_spellIds[i] == id) return true;
    return false;
}
// Witch / Half-Witch: Damage(attackerId, targetId, amount, type, source, dir, ...)
// The player's outgoing damage is scaled up; each scaled hit costs the player HP ("grief"), never below 1.
static double s_witchMul = 1.5, s_hwMul = 1.2; static int s_witchCostEvery = 1, s_hwCostEvery = 3; static double s_griefHp = 1;
static int s_hitCount;
static void LoadWitchConfig() {
    std::string ini = g_modDir + "config.ini"; char b[32];
    GetPrivateProfileStringA("Witch", "DamageMul", "1.5", b, sizeof b, ini.c_str()); s_witchMul = atof(b);
    GetPrivateProfileStringA("HalfWitch", "DamageMul", "1.2", b, sizeof b, ini.c_str()); s_hwMul = atof(b);
    s_witchCostEvery = GetPrivateProfileIntA("Witch", "HitsPerGrief", 1, ini.c_str());
    s_hwCostEvery = GetPrivateProfileIntA("HalfWitch", "HitsPerGrief", 3, ini.c_str());
    GetPrivateProfileStringA("Witch", "GriefHP", "1", b, sizeof b, ini.c_str()); s_griefHp = atof(b);
    if (!(s_witchMul >= 1 && s_witchMul <= 5)) s_witchMul = 1.5;
    if (!(s_hwMul >= 1 && s_hwMul <= 5)) s_hwMul = 1.2;
    if (s_witchCostEvery < 1) s_witchCostEvery = 1;
    if (s_hwCostEvery < 1) s_hwCostEvery = 1;
    if (!(s_griefHp >= 0 && s_griefHp <= 50)) s_griefHp = 1;
}
extern double StatusDamageMul(void*); extern void* WorldInst(int);
static bool IsEnemyT(void* t) { extern bool IsEnemy(void*); return IsEnemy(t); }
static RValue* DamageInner(void* self, void* other, RValue* res, int argc, RValue** args);
DECL_HOOK(Damage) {
    // Divine Buster (a vanilla EnergyBeam made multi-hit) does not go through walls: a target the beam's start
    // cannot see takes nothing
    extern void* g_curOurBeam; extern bool LosTo(float, float, void*);
    if (g_inOurBeam && g_curOurBeam && argc >= 2 && (args[1]->kind & 0xFFFFFF) == VALUE_REAL) {
        void* t = WorldInst((int)args[1]->real);
        float bx = *(float*)((char*)g_curOurBeam + 0xB4), by = *(float*)((char*)g_curOurBeam + 0xB8);
        if (t && !LosTo(bx, by + 6, t)) { DLog("BEAM: %g behind a wall (beam at %.0f,%.0f)", args[1]->real, bx, by); if (res) { res->kind = VALUE_REAL; res->real = 0; } return res; }
    }
    // our statuses (erosion, transform, wings...) change the damage the target takes
    if (argc >= 3 && (args[1]->kind & 0xFFFFFF) == VALUE_REAL && (args[2]->kind & 0xFFFFFF) == VALUE_REAL && args[2]->real > 0) {
        void* t = WorldInst((int)args[1]->real);
        double m = t ? StatusDamageMul(t) : 1;
        // witch race passives: Body of Grief (-10% taken), Labyrinth (enemies near the witch take +10%)
        extern bool MagicWitchRace(); void* pl = PlayerInst();
        if (pl && t && MagicWitchRace()) {
            extern float PosX(void*); extern float PosY(void*); extern bool IsEnemy(void*);
            if (t == pl) m *= 0.9;
            else if (IsEnemy(t)) { float dx = PosX(t) - PosX(pl), dy = PosY(t) - PosY(pl); if (dx * dx + dy * dy < 128.f * 128.f) m *= 1.1; }
        }
        if (pl && t == pl) { extern double MagicSoulBodyTaken(void*, bool); m *= MagicSoulBodyTaken(pl, argc >= 7); }   // Soul Gem Body
        if (pl && t == pl) { extern double MagicCorruptionTaken(); m *= MagicCorruptionTaken(); }   // Despairing (normal form, gauge high)
        {   // advanced kits: Exceed / Sonic jackets, Blaster; Fangs erosion and Sonic Drive lightning on the player's hits
            extern double AdvDamageMul(bool, bool, bool, bool); extern void AdvOnPlayerHit(void*, bool, bool);
            bool byP = pl && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[0]->real == *(int*)((char*)pl + 0x78);
            bool spell = (argc > 4 && (IsSpellSource(args[4]) || SpellSourceAbility(args[4]) >= 0)) || IsSpellInst(self) || g_curCastAb >= 0;
            m *= AdvDamageMul(byP, pl && t == pl, spell, argc <= 6);
            {
                extern double SpireRelicDamageMul(void*, bool, bool, bool, bool);
                extern double SpireEnemyDamageMul(void*, void*);
                extern void SpireRelicOnHit(void*, void*, bool, bool, double);
                extern void SpireArenaOnEnemyHit(void*, void*, double);
                void* atk = (args[0]->kind & 0xFFFFFF) == VALUE_REAL ? WorldInst((int)args[0]->real) : nullptr;
                m *= SpireRelicDamageMul(pl, byP, pl && t == pl, spell, argc <= 6);
                m *= SpireEnemyDamageMul(atk, t);
                if (byP && t && t != pl && IsEnemyT(t)) SpireRelicOnHit(pl, t, spell, argc <= 6, args[2]->real * m);
                SpireArenaOnEnemyHit(t, atk, args[2]->real * m);
            }
            if (byP && t && t != pl && IsEnemyT(t)) AdvOnPlayerHit(t, spell, argc <= 6);
            if (byP && t && t != pl) { extern double MagicCurseDamageMul(); m *= MagicCurseDamageMul(); }   // curse levels (permanent witch)
        }
        // Devil Wings: the player's direct hits curse for 3 s
        if (pl && t && argc >= 7 && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[0]->real == *(int*)((char*)pl + 0x78) && IsEnemyT(t)) {
            extern bool StatusHas(void*, int); extern double StatusPower(void*, int); extern void StatusApply(int, void*, void*, int, double);
            if (StatusHas(pl, 8)) StatusApply(4, t, pl, 180, StatusPower(pl, 8));
        }
        // on-hit effects of the vanilla-based mod spells (tagged by the instance that hits)
        if (t && argc > 4) {
            int sab = SpellSourceAbility(args[4]);
            if (sab < 0) sab = SpellInstAbility(self);
            // a hit dealt while the incantation itself runs (Spark strikes at once) has no tagged instance yet
            if (sab < 0 && g_curCastAb >= 0 && pl && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[0]->real == *(int*)((char*)pl + 0x78)) sab = g_curCastAb;
            extern void StatusApply(int, void*, void*, int, double);
            if (sab == 312 && rand() % 4 == 0) StatusApply(2, t, pl, 60, 0);    // Photon Lancer: paralysis 1 s
            if (sab == 331) StatusApply(3, t, pl, 60, 0);                       // Guillotine Rail: time stop 1 s
        }
        {   // familiars: their own hits (passives) and the choir's aura
            extern int FamiliarCount(); extern double FamiliarDamageMul(int, void*);
            if (FamiliarCount() && t) m *= FamiliarDamageMul((args[0]->kind & 0xFFFFFF) == VALUE_REAL ? (int)args[0]->real : -1, t);
        }
        {   // second-row kits (kits.cpp): auras, stances, passives; shields / dodges / Countless Loops on the player
            extern double KitDamageMul(void*, void*, bool, bool, bool, bool, int); extern void KitOnPlayerHit(void*, bool); extern double KitIncoming(void*, double, bool);
            bool byP = pl && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[0]->real == *(int*)((char*)pl + 0x78);
            bool spell = (argc > 4 && (IsSpellSource(args[4]) || SpellSourceAbility(args[4]) >= 0)) || IsSpellInst(self) || g_curCastAb >= 0;
            bool dot = argc <= 6;
            int sab = argc > 4 ? SpellSourceAbility(args[4]) : -1; if (sab < 0) sab = SpellInstAbility(self); if (sab < 0 && byP) sab = g_curCastAb;
            {   extern bool WpnIsPlayerArrow(int);   // bow arrows are weapon hits; spell arrows (306) are tagged via IsSpellInst
                if (!IsSpellInst(self) && byP && argc > 4 && (args[4]->kind & 0xFFFFFF) == VALUE_REAL && WpnIsPlayerArrow((int)args[4]->real)) { spell = false; sab = -1; } }
            void* atk = (args[0]->kind & 0xFFFFFF) == VALUE_REAL ? WorldInst((int)args[0]->real) : nullptr;
            m *= KitDamageMul(atk, t, byP, pl && t == pl, spell, dot, sab);
            if (byP && t && t != pl && IsEnemyT(t) && !dot) KitOnPlayerHit(t, spell);
            { extern double WpnDamageMul(void*, bool, bool, bool, int); extern void WpnOnHit(void*, bool, bool, double);   // exclusive weapons
              if (byP && t && t != pl && IsEnemyT(t)) {
                if (g_debugMode) DLog("HIT: player hit %.1f argc %d spell %d (src %d inst %d sab %d cast %d) dot %d", args[2]->real, argc, spell, argc > 4 && IsSpellSource(args[4]), IsSpellInst(self), sab, g_curCastAb, dot);
                m *= WpnDamageMul(t, byP, spell, dot, sab); WpnOnHit(t, spell, dot, args[2]->real * m); } }
            if (pl && t == pl) { double a = args[2]->real * m, na = KitIncoming(atk, a, dot); if (na != a) m = na / args[2]->real; }
        }
        if (m != 1) {
            RValue amt = *args[2]; amt.real *= m;
            RValue* a2[16]; int n = argc < 16 ? argc : 16;
            for (int i = 0; i < n; i++) a2[i] = args[i];
            a2[2] = &amt;
            return DamageInner(self, other, res, n, a2);
        }
    }
    return DamageInner(self, other, res, argc, args);
}
static RValue* DamageInner(void* self, void* other, RValue* res, int argc, RValue** args) {
    if (g_inOurBeam) { g_beamDamageCalls++; }
    if (g_debugMode && argc >= 3 && (args[1]->kind & 0xFFFFFF) == VALUE_REAL && (args[2]->kind & 0xFFFFFF) == VALUE_REAL) {
        extern int g_dbgTargetId, g_atHits; extern double g_atDealt, g_atTaken;
        void* pl = PlayerInst(); int pid = pl ? *(int*)((char*)pl + 0x78) : -1;
        if ((args[0]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[0]->real == pid && args[2]->real > 0) { g_atHits++; g_atDealt += args[2]->real; }
        if ((int)args[1]->real == pid && args[2]->real > 0) g_atTaken += args[2]->real;
        if (g_dbgTargetId)
            DLog("DMG %g -> %g%s: %.2f, argc %d", (args[0]->kind & 0xFFFFFF) == VALUE_REAL ? args[0]->real : -1.0, args[1]->real,
                 (int)args[1]->real == g_dbgTargetId ? " (test rat)" : "", args[2]->real, argc);
    }
    {   // autotest: every hit on the test rat (amount before the spell multiplier)
        extern int g_dbgTargetId, g_atRatHits, g_atCastId; extern double g_atRatRaw, g_atRatFirst;
        int hsab = argc > 4 ? SpellSourceAbility(args[4]) : -1; if (hsab < 0) hsab = SpellInstAbility(self); if (hsab < 0) hsab = g_curCastAb;
        if (g_dbgTargetId && hsab == g_atCastId && argc >= 3 && (args[1]->kind & 0xFFFFFF) == VALUE_REAL && (int)args[1]->real == g_dbgTargetId &&
            (args[2]->kind & 0xFFFFFF) == VALUE_REAL && args[2]->real > 0) { if (!g_atRatHits++) g_atRatFirst = args[2]->real; g_atRatRaw += args[2]->real;
            if (argc > 4) Log("AT: rat hit %.2f, argc %d, source kind %d value %g / '%s' -> ability %d", args[2]->real, argc, args[4]->kind & 0xFFFFFF,
                (args[4]->kind & 0xFFFFFF) == VALUE_REAL ? args[4]->real : 0.0, (args[4]->kind & 0xFFFFFF) == VALUE_STRING && args[4]->str ? args[4]->str->str : "", hsab); }
    }
    void* p = PlayerInst();
    if (p && argc >= 3 && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && (args[2]->kind & 0xFFFFFF) == VALUE_REAL &&
        (int)args[0]->real == *(int*)((char*)p + 0x78) && args[2]->real > 0) {
        extern int MagicForm(); extern double MagicSpellPowerMul(void*); extern int g_wpnShot;
        int form = MagicForm();
        bool isW = form == 1, isHW = form == 2;
        // WpnDeal (g_wpnShot > 0) already passes Pow(p) which includes MagicSpellPowerMul(p): don't double-multiply it
        bool spell = !g_wpnShot && ((argc > 4 && IsSpellSource(args[4])) || IsSpellInst(self) || g_curCastAb >= 0);
        extern int MagicFormRank(); bool fr2 = MagicFormRank() >= 2;   // rank 2: Witch x1.7, Half-Witch x1.3 and grief every 5th hit
        double mul = (spell ? MagicSpellPowerMul(p) : 1) * (isW ? s_witchMul + (fr2 ? 0.2 : 0) : isHW ? s_hwMul + (fr2 ? 0.1 : 0) : 1);
        if (spell && !isW && !isHW) {   // ENG-scaled spell hit, no form
            RValue amt = *args[2]; amt.real *= mul;
            RValue* a2[16]; int n = argc < 16 ? argc : 16;
            for (int i = 0; i < n; i++) a2[i] = args[i];
            a2[2] = &amt;
            return o_Damage(self, other, res, n, a2);
        }
        if (isW || isHW) {
            // never modify the caller's value in place (it may be an instance variable): pass a copy
            RValue amt = *args[2]; amt.real *= mul;
            RValue* a2[16]; int n = argc < 16 ? argc : 16;
            for (int i = 0; i < n; i++) a2[i] = args[i];
            a2[2] = &amt;
            // grief is charged only for real hits: beams call Damage every frame and Damage skips
            // targets that HasBeenHit() reports as already hit (our HasBeenHit hook flags that).
            // Without the HasBeenHit hook we cannot tell, so fall back to at most one charge per 400ms.
            extern int g_hitDeduped, g_hbhHooked;
            g_hitDeduped = 0;
            RValue* out = o_Damage(self, other, res, n, a2);
            static DWORD lastGrief; DWORD now = GetTickCount();
            // damage-over-time: every vanilla Buff_* tick (burn, poison, bleed, acid...) calls Damage with 6
            // arguments; direct hits (PerformSlash melee, projectiles, beams) pass 7
            bool dot = argc <= 6;
            bool direct = !dot;
            extern bool GriefPurified();
            bool realHit = direct && !GriefPurified() && (g_hbhHooked ? !g_hitDeduped : (now - lastGrief >= 400));
            if (direct && GriefPurified() && !g_hitDeduped) DLog("WITCH: grief skipped (purified by Law of Cycles)");
            if (realHit) lastGrief = now;
            if (realHit && ++s_hitCount % (isW ? s_witchCostEvery : s_hwCostEvery + (fr2 ? 2 : 0)) == 0) {
                RValue* hp = InstVar(p, 861);   // Health
                if (hp && (hp->kind & 0xFFFFFF) == VALUE_REAL && hp->real > 1) hp->real = hp->real - s_griefHp < 1 ? 1 : hp->real - s_griefHp;
                { DLog("WITCH: %s dmg %.2f -> %.2f, player Health %.2f, type %g, src %s, argc %d", isW ? "Witch" : "HalfWitch", args[2]->real, amt.real, hp ? hp->real : -1,
                    argc > 3 && (args[3]->kind & 0xFFFFFF) == VALUE_REAL ? args[3]->real : -1.0, argc > 4 && (args[4]->kind & 0xFFFFFF) == VALUE_STRING && args[4]->str ? args[4]->str->str : "-", argc); }
            }
            return out;
        }
    }
    return o_Damage(self, other, res, argc, args);
}
DECL_HOOK(ScreenShake) {
    if (g_shakes++ < 5) DLog("ScreenShake argc=%d", argc);
    return o_ScreenShake(self, other, res, argc, args);
}

static bool Hook(const char* name, void* detour, void** orig) {
    void* t = FindScript(name);
    if (!t) { Log("HOOK SKIP %s: not found", name); return false; }
    if (MH_CreateHook(t, detour, orig) != MH_OK || MH_EnableHook(t) != MH_OK) {
        Log("HOOK FAIL %s", name); return false;
    }
    Log("hooked %s @ %p", name, t);
    return true;
}


static void Boot() {
    char p[MAX_PATH]; GetModuleFileNameA(nullptr, p, MAX_PATH);
    g_dir = p; g_dir = g_dir.substr(0, g_dir.find_last_of("\\/") + 1);
    g_modDir = g_dir + "DredMod\\";
    CreateDirectoryA((g_dir + "DredMod").c_str(), nullptr);
    g_debugMode = GetFileAttributesA((g_modDir + "debug.txt").c_str()) != INVALID_FILE_ATTRIBUTES ||
                  GetFileAttributesA((g_modDir + "autotest.txt").c_str()) != INVALID_FILE_ATTRIBUTES;
    {   // normal play: one session per log; debug mode: append, but start over past 2 MB
        std::string lp = g_modDir + "log.txt";
        WIN32_FILE_ATTRIBUTE_DATA fa;
        bool big = GetFileAttributesExA(lp.c_str(), GetFileExInfoStandard, &fa) && (fa.nFileSizeHigh || fa.nFileSizeLow > 2u * 1024 * 1024);
        g_log = fopen(lp.c_str(), (g_debugMode && !big) ? "a" : "w");
    }
    g_base = (uintptr_t)GetModuleHandleA(nullptr);
    Log("DredMod boot, base=%p", (void*)g_base);
    { extern bool RedirectWad(const std::string&); RedirectWad(g_dir + "DredMod/data.win"); }
    if (!LoadScriptTable()) { Log("script table not recognised -> mod disabled (vanilla run)"); return; }
    LoadWitchConfig();
    { extern void LoadSpellConfig(); LoadSpellConfig(); }
    if (MH_Initialize() != MH_OK) { Log("MinHook init failed -> disabled"); return; }
    g_helpers = GmlInitHelpers();
    { extern void GmlFnInit(); GmlFnInit(); }
    if (g_helpers) { extern void MagicInit(); MagicInit(); extern void WeaponsInit(); WeaponsInit(); }
    { extern void ErrorHookInit(); ErrorHookInit(); }
    { extern void CrashInit(); CrashInit(); }
    { extern void BuffUiInit(); BuffUiInit(); }
    { extern void SpireInit(); SpireInit(); }
    if (g_helpers) { extern void ParticleGuardInit(); ParticleGuardInit(); }
    { extern void CapsInit(int, int); CapsInit(138, 398); }   // highest class id 137 (companions), ability 397: a loop past the last row reads out of bounds
    Hook("gml_Script_InitClasses", (void*)h_InitClasses, (void**)&o_InitClasses);
    Hook("gml_Script_InitAbilities", (void*)h_InitAbilities, (void**)&o_InitAbilities);
    Hook("gml_Script_LoadLanguageFiles", (void*)h_LoadLanguageFiles, (void**)&o_LoadLanguageFiles);
    Hook("gml_Script_LoadOutItem", (void*)h_LoadOutItem, (void**)&o_LoadOutItem);
    Hook("gml_Script_SetUp_Caster", (void*)h_SetUp_Caster, (void**)&o_SetUp_Caster);
    Hook("gml_Script_SaveSettings", (void*)h_SaveSettings, (void**)&o_SaveSettings);
    Hook("gml_Script_ReplaceClassSlot", (void*)h_ReplaceClassSlot, (void**)&o_ReplaceClassSlot);
    Hook("gml_Object_Character_Step_0", (void*)h_CharStep, (void**)&o_CharStep);
    Hook("gml_Object_Character_Create_0", (void*)h_CharCreate, (void**)&o_CharCreate);
    if (g_helpers && VfxInit()) {
        Hook("gml_Script_Incantation_EnergyMissile", (void*)h_Incantation_EnergyMissile, (void**)&o_Incantation_EnergyMissile);
        Hook("gml_Script_Incantation_EnergyBeam", (void*)h_Incantation_EnergyBeam, (void**)&o_Incantation_EnergyBeam);
        Hook("gml_Script_Incantation_Barrier", (void*)h_Incantation_Barrier, (void**)&o_Incantation_Barrier);
        Hook("gml_Script_ExpendEnergy", (void*)h_ExpendEnergy, (void**)&o_ExpendEnergy);
        Hook("gml_Script_AddFlux", (void*)h_AddFlux, (void**)&o_AddFlux);
        Hook("gml_Script_Incantation_EnergyBolt", (void*)h_Incantation_EnergyBolt, (void**)&o_Incantation_EnergyBolt);
        Hook("gml_Script_Incantation_Arrows", (void*)h_Incantation_Arrows, (void**)&o_Incantation_Arrows);
        Hook("gml_Script_Incantation_Cure", (void*)h_Incantation_Cure, (void**)&o_Incantation_Cure);
        Hook("gml_Script_Incantation_UltimateRestore", (void*)h_Incantation_UltimateRestore, (void**)&o_Incantation_UltimateRestore);
        Hook("gml_Script_Incantation_Pause", (void*)h_Incantation_Pause, (void**)&o_Incantation_Pause);
        Hook("gml_Script_Incantation_FireBomb", (void*)h_Incantation_FireBomb, (void**)&o_Incantation_FireBomb);
        Hook("gml_Script_Incantation_Unwind", (void*)h_Incantation_Unwind, (void**)&o_Incantation_Unwind);
        Hook("gml_Script_Incantation_Spark", (void*)h_Incantation_Spark, (void**)&o_Incantation_Spark);
        Hook("gml_Script_Incantation_WindDash", (void*)h_Incantation_WindDash, (void**)&o_Incantation_WindDash);
        Hook("gml_Script_Incantation_VileAura", (void*)h_Incantation_VileAura, (void**)&o_Incantation_VileAura);
        Hook("gml_Script_Incantation_PoisonOrb", (void*)h_Incantation_PoisonOrb, (void**)&o_Incantation_PoisonOrb);
        Hook("gml_Script_Incantation_SoulStealer", (void*)h_Incantation_SoulStealer, (void**)&o_Incantation_SoulStealer);
        Hook("gml_Script_Incantation_AcidFang", (void*)h_Incantation_AcidFang, (void**)&o_Incantation_AcidFang);
        BeamInit();
        { extern void DebugInit(); DebugInit(); }
        Hook("gml_Script_Damage", (void*)h_Damage, (void**)&o_Damage);
        Hook("gml_Script_PlaySound", (void*)h_PlaySound, (void**)&o_PlaySound);
        Hook("gml_Script_PlaySoundAt", (void*)h_PlaySoundAt, (void**)&o_PlaySoundAt);
        { extern void HudHookInit(); HudHookInit(); }
    }
    Hook("gml_Script_ShoutIncantation", (void*)h_ShoutIncantation, (void**)&o_ShoutIncantation);
    Hook("gml_Script_EligableForClass", (void*)h_EligableForClass, (void**)&o_EligableForClass);
    Hook("gml_Script_ScreenShake", (void*)h_ScreenShake, (void**)&o_ScreenShake);
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_self = h; DisableThreadLibraryCalls(h); Boot(); }
    if (reason == DLL_PROCESS_DETACH) Log("EXIT: normal process exit");   // missing after a session = killed / crashed
    return TRUE;
}
