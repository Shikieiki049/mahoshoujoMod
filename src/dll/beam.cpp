// DredMod: Divine Buster = sustained multi-hit bombardment.
// Vanilla EnergyBeam (obj 191) Step (reversed 2024-07-13 build):
//   if HitTimer >= 10 { Hits--; HitTimer = 0 }      HitTimer += GetSpeed()   (Hits starts at 1, Timer ~30)
//   if Hits > 0 -> damage pass over characters on the beam line -> Damage(...)
//   Damage() skips targets for which HasBeenHit(target, beam) is true and then AddHitter()s them,
//   so a vanilla beam hits each target exactly once.
// For beams created by Nanoha's cast we keep the damage pass armed for the whole beam lifetime and
// let HasBeenHit report "not hit yet" once every TickFrames frames -> one hit per tick.
// Per-hit damage is scaled by HitScale. All values come from DredMod\config.ini [DivineBuster].
#include "gml.h"
#include "MinHook.h"
#include <windows.h>
#include <map>
#include <string>
RValue* InstVar(void* inst, int slot);
extern std::string g_modDir;
extern void* FindScript(const char* name);

enum { OBJ_ENERGYBEAM = 191, V_HITS = 0x36c, V_HITTIMER = 0x36e, V_TIMER = 0x649, V_DAMAGE = 0x254 };
typedef void (__cdecl* EventFn)(void* self, void* other);
static EventFn o_BeamStep;
static GmlScript o_HasBeenHit;
struct BeamState { int frames; bool scaled; int maxHits; double scale; };
int g_beamHitsMul = 1; double g_beamScaleMul = 1;   // set by the caster for beams created in this cast
static std::map<void*, BeamState> s_ours;
static int s_tickFrames = 6, s_maxHits = 5, s_logBudget = 40;
static double s_hitScale = 0.35;
static int s_allowRehit;   // set while one of our beams is in a re-hit frame
int g_beamDamageCalls, g_inOurBeam; void* g_curOurBeam;
int g_hitDeduped, g_hbhHooked;   // set when HasBeenHit reports "already hit" (Damage then skips the target)

static bool IsReal(RValue* v) { return v && (v->kind & 0xFFFFFF) == VALUE_REAL; }

void OnNanohaCreated(int obj, void* inst) {
    if (obj == OBJ_ENERGYBEAM && s_ours.size() < 64) s_ours[inst] = BeamState{0, false, s_maxHits * g_beamHitsMul, s_hitScale * g_beamScaleMul};
}

static void BeamStepInner(void* self, void* other) {
    auto it = s_ours.find(self);
    if (it == s_ours.end()) { o_BeamStep(self, other); return; }
    BeamState& st = it->second;
    RValue* hits = InstVar(self, V_HITS);
    RValue* ht = InstVar(self, V_HITTIMER);
    RValue* tm = InstVar(self, V_TIMER);
    RValue* dmg = InstVar(self, V_DAMAGE);
    if (!IsReal(hits) || !IsReal(ht) || !IsReal(tm)) { s_ours.erase(it); o_BeamStep(self, other); return; }  // not what we expect: vanilla
    if (!st.scaled && IsReal(dmg)) { dmg->real *= st.scale; st.scaled = true; }
    int tickIdx = st.frames / s_tickFrames;
    bool armed = tickIdx < st.maxHits;
    if (armed && ht->real >= 10 && hits->real <= 1) hits->real += 1;   // cancel the window decrement
    s_allowRehit = armed && st.frames > 0 && st.frames % s_tickFrames == 0;
    int before = g_beamDamageCalls;
    g_inOurBeam++; g_curOurBeam = self;
    o_BeamStep(self, other);
    g_inOurBeam--; g_curOurBeam = nullptr;
    s_allowRehit = 0;
    if (g_debugMode && s_logBudget > 0 && g_beamDamageCalls != before) {
        s_logBudget--;
        extern void* g_dbgTarget; RValue* hp = g_dbgTarget ? InstVar(g_dbgTarget, 861) : nullptr;
        Log("BUSTER %p frame %d: %d hit(s), per-hit dmg %.2f, test target Health %.2f", self, st.frames, g_beamDamageCalls - before, IsReal(dmg) ? dmg->real : -1, IsReal(hp) ? hp->real : -1);
    }
    st.frames++;
    if (tm->real <= 0) s_ours.erase(self);   // beam is finishing; never touch this pointer again
}

extern void TracePush(const char*); extern void TracePop();
static void __cdecl h_BeamStep(void* self, void* other) { TracePush("Object_EnergyBeam_Step_0"); BeamStepInner(self, other); TracePop(); }
static RValue* __cdecl h_HasBeenHit(void* self, void* other, RValue* res, int argc, RValue** args) {
    if (g_inOurBeam && s_allowRehit && res) {
        res->kind = VALUE_REAL; res->real = 0;
        return res;
    }
    RValue* r = o_HasBeenHit(self, other, res, argc, args);
    if (r && (r->kind & 0xFFFFFF) == VALUE_REAL && r->real != 0) g_hitDeduped = 1;
    return r;
}

static void LoadConfig() {
    std::string ini = g_modDir + "config.ini";
    s_tickFrames = GetPrivateProfileIntA("DivineBuster", "TickFrames", 6, ini.c_str());
    s_maxHits = GetPrivateProfileIntA("DivineBuster", "MaxHits", 5, ini.c_str());
    char b[32]; GetPrivateProfileStringA("DivineBuster", "HitScale", "0.35", b, sizeof b, ini.c_str());
    s_hitScale = atof(b);
    if (s_tickFrames < 2) s_tickFrames = 2;
    if (s_maxHits < 1) s_maxHits = 1;
    if (s_maxHits > 20) s_maxHits = 20;
    if (!(s_hitScale > 0 && s_hitScale <= 2)) s_hitScale = 0.35;
}

bool BeamInit() {
    LoadConfig();
    void* t = FindScript("gml_Object_EnergyBeam_Step_0");
    void* h = FindScript("gml_Script_HasBeenHit");
    if (!t || !h) { Log("BEAM: step/HasBeenHit not found -> multi-hit disabled"); return false; }
    if (MH_CreateHook(h, (void*)h_HasBeenHit, (void**)&o_HasBeenHit) != MH_OK) { Log("BEAM: HasBeenHit hook failed"); return false; }
    if (MH_CreateHook(t, (void*)h_BeamStep, (void**)&o_BeamStep) != MH_OK) { MH_RemoveHook(h); Log("BEAM: step hook failed"); return false; }
    if (MH_EnableHook(h) != MH_OK || MH_EnableHook(t) != MH_OK) { MH_RemoveHook(h); MH_RemoveHook(t); Log("BEAM: enable failed"); return false; }
    g_hbhHooked = 1;
    Log("BEAM: Divine Buster multi-hit on (tick %d frames, max %d hits, x%.2f per hit)", s_tickFrames, s_maxHits, s_hitScale);
    return true;
}
