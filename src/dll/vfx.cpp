// DredMod VFX: re-skin projectiles created by Nanoha's spells.
// Mechanism: while one of our ability scripts runs ("cast scope"), every instance the runtime
// creates is recorded; after the original script returns, known projectile objects get our sprite.
#include "gml.h"
#include "MinHook.h"
#include <vector>
#include <string.h>

typedef void* (__cdecl* CreateFn)(int obj, float x, float y);
typedef void (__thiscall* SetSpriteFn)(void* inst, int spr);
static CreateFn o_Create;
static SetSpriteFn s_setSprite;
static int s_scope;
static std::vector<std::pair<int, void*>> s_created;

void NoteSpellInstance(int id);
static void* __cdecl h_Create(int obj, float x, float y) {
    void* inst = o_Create(obj, x, y);
    extern void* g_lastCreatedChar; extern int g_captureCreate;
    extern int g_logCreate;
    extern int g_createCount;
    if (g_logCreate && inst) g_createCount++;
    if ((g_captureCreate || g_logCreate) && inst) DLog("DEBUG: created obj %d -> %p", obj, inst);
    if (g_captureCreate && inst && !g_lastCreatedChar) g_lastCreatedChar = inst;
    if (s_scope && inst && s_created.size() < 256) { s_created.push_back({obj, inst}); NoteSpellInstance(*(int*)((char*)inst + 0x78)); }
    return inst;
}

bool VfxInit() {
    static const unsigned char sigCreate[] = {0x56,0x8b,0x74,0x24,0x08,0x56,0xe8};
    static const unsigned char sigSpr[] = {0x53,0x56,0x8b,0x74,0x24,0x0c,0x57,0x8b,0xf9,0x56,0x89,0xb7,0x8c,0x00,0x00,0x00};
    void* pc = (void*)(g_base + 0xC47DF0); void* ps = (void*)(g_base + 0xB47AA0);
    if (memcmp(pc, sigCreate, sizeof sigCreate) || memcmp(ps, sigSpr, sizeof sigSpr)) {
        Log("VFX: runtime signatures mismatch -> projectile reskin disabled"); return false;
    }
    s_setSprite = (SetSpriteFn)ps;
    if (MH_CreateHook(pc, (void*)h_Create, (void**)&o_Create) != MH_OK || MH_EnableHook(pc) != MH_OK) {
        Log("VFX: hook Create failed"); return false;
    }
    Log("VFX: instance-create hook ok");
    return true;
}

// instance builtins (GMS 1.4 CInstance): +0xA8 image_blend (0xBBGGRR), +0xB4/+0xB8 x/y
int VfxScopeSize() { return (int)s_created.size(); }
int VfxScopeObj(int i) { return i >= 0 && i < (int)s_created.size() ? s_created[i].first : -1; }
void* VfxScopeInst(int i) { return i >= 0 && i < (int)s_created.size() ? s_created[i].second : nullptr; }
void VfxShiftSince(int from, float dx, float dy) {
    for (int i = from; i < (int)s_created.size(); i++) {
        char* p = (char*)s_created[i].second;
        *(float*)(p + 0xB4) += dx; *(float*)(p + 0xB8) += dy;
    }
}
// Rose Bow: Pierce (kit 347): Arrows of Light (306) pierce enemies (Projectile var 1213 Pierces) while still stopping at walls
static void ApplyArrowPierce() {
    extern int g_curCastAb; extern bool KitToggleOn(int); extern RValue* InstVar(void*, int);
    if (g_curCastAb != 306 || !KitToggleOn(347)) return;
    int n = 0;
    for (auto& c : s_created) if ((c.first == 131 /*Arrow*/ || c.first == 137 /*EnergyArrow*/ || c.first == 130 || c.first == 143) && c.second) {
        if (RValue* pr = InstVar(c.second, 1213)) { pr->kind = VALUE_REAL; pr->real = 99; n++; }
    }
    if (n > 0) DLog("KIT: Rose Bow Pierce set Pierces=99 on %d Arrow(s)", n);
}
// Ends the scope tinting every created instance (blend < 0: leave as is). Returns how many were tinted.
int VfxEndScopeTint(int blend) {
    if (s_scope > 0) s_scope--;
    if (s_scope != 0) return 0;
    ApplyArrowPierce();
    int n = 0;
    for (auto& c : s_created) if (blend >= 0) { *(int*)((char*)c.second + 0xA8) = blend; n++; }
    s_created.clear();
    return n;
}
void VfxBeginScope() { s_scope++; if (s_scope == 1) s_created.clear(); }
// Ends scope; for each created instance whose object is objs[i], applies sprs[i] (if >= 0).
void OnNanohaCreated(int obj, void* inst);
int VfxEndScope(const int* objs, const int* sprs, int n, bool log) {
    if (s_scope > 0) s_scope--;
    int changed = 0;
    if (s_scope != 0) return 0;
    ApplyArrowPierce();
    for (auto& c : s_created) {
        bool hit = false;
        OnNanohaCreated(c.first, c.second);
        for (int i = 0; i < n; i++)
            if (objs[i] == c.first && sprs[i] >= 0 && s_setSprite) { s_setSprite(c.second, sprs[i]); changed++; hit = true; }
        if (log && !hit) DLog("VFX: cast created obj %d (unchanged)", c.first);
    }
    s_created.clear();
    return changed;
}

// Effect objects (Particle, Twinkle) whose creator never set their motion variables make their Step event
// raise "REAL argument is unset" and the game exits. Give missing values neutral defaults first.
RValue* InstVar(void* inst, int slot);
extern void* FindScript(const char* name);
typedef void (__cdecl* StepFn)(void* self, void* other);
struct VarDef { int slot; double def; };
static const VarDef kParticleVars[] = {{1479, 0}, {1364, 1}, {1459, 0}, {1742, 0}, {1744, 0}, {633, 0}};   // Spin Scale Speed Z ZSpeed Direction
static const VarDef kTwinkleVars[] = {{1459, 0}, {633, 0}};                                               // Speed Direction
static int s_particleFixes;
static void FixVars(void* self, const VarDef* v, int n, const char* what) {
    for (int i = 0; i < n; i++) {
        RValue* r = InstVar(self, v[i].slot);
        if (!r) continue;
        int k = r->kind & 0xFFFFFF;
        if (k == VALUE_REAL || k == 7 /*INT32*/ || k == 10 /*INT64*/ || k == 13 /*BOOL*/) continue;
        r->kind = VALUE_REAL; r->real = v[i].def;
        if (s_particleFixes++ < 20) Log("VFX: %s var %d was unset (kind %x) -> %g", what, v[i].slot, k, v[i].def);
    }
}
static StepFn o_ParticleStep, o_TwinkleStep;
static void __cdecl h_ParticleStep(void* self, void* other) { FixVars(self, kParticleVars, 6, "Particle"); o_ParticleStep(self, other); }
static void __cdecl h_TwinkleStep(void* self, void* other) { FixVars(self, kTwinkleVars, 2, "Twinkle"); o_TwinkleStep(self, other); }
static void Guard(const char* name, void* h, StepFn* o) {
    void* t = FindScript(name);
    if (!t || MH_CreateHook(t, h, (void**)o) != MH_OK || MH_EnableHook(t) != MH_OK) Log("VFX: guard for %s unavailable", name);
}
void ParticleGuardInit() {
    Guard("gml_Object_Particle_Step_0", (void*)h_ParticleStep, &o_ParticleStep);
    Guard("gml_Object_Twinkle_Step_0", (void*)h_TwinkleStep, &o_TwinkleStep);
}
