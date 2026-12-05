// DredMod: raise the hard-coded class / ability id caps used by the learning UI and class code.
// The runner compiles `for (i = 0; i < 108; i++)` as `addsd xmm0, [0x119c890 (-108.0)]` (and -303.0 at
// 0x119df88 for ability-indexed loops). Those constants are shared, so instead of changing them we
// redirect the 4-byte operand of each *audited* loop instruction to our own constant.
// All-or-nothing per group: if any site does not have the expected bytes, the group is left untouched.
#include "gml.h"
#include <windows.h>
#include <string.h>

static const unsigned VA_CLASS_CAP = 0x0119c890, VA_ABIL_CAP = 0x0119df88;
// operand addresses (RVA + 0x400000 image base) of `f2 0f 58 05 <disp32>`
static const unsigned kClassSites[] = {
    0x00417a9d,  // InitClasses: placeholder init of Class_Data
    0x00981ffc,  // EligableForClass
    0x00b42cdd,  // HUD Draw: learnable-class list
    0x00b4442d,  // HUD Draw: learnable-class list (2)
    0x00a409dd,  // DrawClassAndChildren (class tree)
};
// NOT patched (audited): AddKill/GetKillCount/DataInitialiser (KillList, 108 entries),
// Menu_Other_69/Menu_Draw_73 (start menu + run records), Character_KeyPress_13 (debug), InitClasses settings.ini loop.
static const unsigned kAbilSites[] = {
    0x004de51d,  // InitAbilities: placeholder init of Ability_Data
    0x00ccb7bd,  // Classes_Create: HasPassiveCache reset
    0x00985f9d,  // AddClass
    0x00984edd,  // LearnClass
    0x0098a03d,  // RemoveClass
    0x0098737d,  // ReplaceClass
    0x0098b3fd,  // ReplaceClassSlot
};
// NOT patched: InitMiscLimbsData (-303 used for an unrelated loop).

static double s_classCap = -108.0, s_abilCap = -303.0;
static int s_classCapN = 108, s_abilCapN = 303;
int ClassCap() { return s_classCapN; }
int AbilityCap() { return s_abilCapN; }

static bool PatchGroup(const char* name, const unsigned* sites, int n, unsigned oldVa, double* newConst) {
    const unsigned char op[4] = {0xf2, 0x0f, 0x58, 0x05};
    for (int i = 0; i < n; i++) {
        unsigned char* p = (unsigned char*)(g_base + (sites[i] - 0x400000));
        unsigned cur; memcpy(&cur, p, 4);
        unsigned want = (unsigned)(g_base + (oldVa - 0x400000));
        if (memcmp(p - 4, op, 4) != 0 || cur != want) {
            Log("CAPS: %s site %08x unexpected bytes -> group left vanilla", name, sites[i]);
            return false;
        }
    }
    for (int i = 0; i < n; i++) {
        unsigned char* p = (unsigned char*)(g_base + (sites[i] - 0x400000));
        DWORD old;
        VirtualProtect(p, 4, PAGE_EXECUTE_READWRITE, &old);
        unsigned nv = (unsigned)(uintptr_t)newConst;
        memcpy(p, &nv, 4);
        VirtualProtect(p, 4, old, &old);
    }
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    return true;
}

void CapsInit(int classCap, int abilCap) {
    s_classCap = -(double)classCap; s_abilCap = -(double)abilCap;
    if (PatchGroup("class", kClassSites, sizeof kClassSites / 4, VA_CLASS_CAP, &s_classCap)) s_classCapN = classCap;
    if (PatchGroup("ability", kAbilSites, sizeof kAbilSites / 4, VA_ABIL_CAP, &s_abilCap)) s_abilCapN = abilCap;
    Log("CAPS: class loops < %d, ability loops < %d", s_classCapN, s_abilCapN);
}
