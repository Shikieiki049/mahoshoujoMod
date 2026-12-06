// DredMod: the Girl race (id 45, features.cpp DefineGirlRace) and its Dress Up ability (342).
// A character's body sprite is copied from the race row (Class_Data field 24) into the instance's Sprite variable
// when it is set up, so a look is changed by writing that variable: only while it still shows one of our girl
// sprites (polymorphs, corpses etc. are left alone). The look is the plain girl or the costume of a magical girl
// whose class the player owns (advanced and witch classes count for their girl).
#include "gml.h"
#include <windows.h>
#include <stdio.h>
#include <initializer_list>
#include <string.h>
#include <stdint.h>
#include "MinHook.h"
void* FindScript(const char* name);

int ModSprite(const char* n);
void* PlayerInst(); RValue* InstVar(void* inst, int slot);
float PosX(void* inst); float PosY(void* inst);
void FxSparks(float x, float y, int n, float speed, int dur, int col, int delay, float grav);
void FxRing(float x, float y, float r0, float r1, int dur, int col, int delay);
void FxGlow(float x, float y, float radius, int dur, int col, int delay);

enum { V_SPRITE = 1496, V_RACESPRITE = 587, LOOKS = 6 };
static const char* kSprite[LOOKS] = {"girl_spr", "girl_madoka_spr", "girl_nanoha_spr", "girl_homura_spr", "girl_fate_spr", "girl_sayaka_spr"};
static const int kOwners[LOOKS][4] = {{0}, {113, 115, 117, 0}, {112, 114, 0, 0}, {108, 116, 118, 0}, {109, 119, 0, 0}, {132, 133, 134, 0}};
static const int kColour[LOOKS] = {0xE6E6F0, 0xB48CF0, 0xF0B48C, 0xE070A0, 0x60DCFF, 0xFFE664};   // BGR: white, pink, blue, violet, gold, aqua
static int s_look = -1;   // -1: the character's own body (a Girl-race character's own body is the plain girl, look 0)
static bool s_gear;   // Show Equipment: draw worn armour over the outfit
static void* s_player; static int s_playerId; static int s_race = -1;   // the player character (any race / class), set every step

static int SprOf(int look) { static int ids[LOOKS] = {-2, -2, -2, -2, -2, -2}; if (ids[look] == -2) ids[look] = ModSprite(kSprite[look]); return ids[look]; }
static bool Owns(void* p, int cls) {   // the player's Class array (slot 485): rows start with the class id
    RValue* v = p ? InstVar(p, 485) : nullptr;
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) return false;
    for (int r = 0; r < v->arr->numRows; r++) { ArrayRow* row = &v->arr->rows[r];
        if (row->length > 0 && (row->arr[0].kind & 0xFFFFFF) == VALUE_REAL && (int)row->arr[0].real == cls) return true; }
    return false;
}
static bool Available(void* p, int look) {
    if (look < 0) return s_race != 45;
    if (look == 0) return true;
    for (int c : kOwners[look]) if (c && Owns(p, c)) return true;
    return false;
}
static int LookOfSprite(double v) { for (int i = 0; i < LOOKS; i++) if (SprOf(i) >= 0 && (int)v == SprOf(i)) return i; return -1; }
static int Effective(void* p) { int l = s_look; if (l < 0 && s_race == 45) l = 0; if (!Available(p, l)) l = s_race == 45 ? 0 : -1; return l; }

// the player instance if it is still the one seen in the last steps
static void* Player() {
    if (!s_player) return nullptr;
    extern void* FindInstance(int id); extern int ForInstances(int, void (*)(void*, void*), void*);
    static int iterOk = 0; if (iterOk == 0) iterOk = ForInstances(-12345, [](void*, void*) {}, nullptr) >= 0 ? 1 : -1;
    if (iterOk > 0 && FindInstance(s_playerId) != s_player) s_player = nullptr;
    return s_player ? s_player : PlayerInst();
}

// Dress Up: the next look the player has (own body, plain girl, then the owned costumes; wraps around)
bool GirlDressUp() {
    void* p = Player(); if (!p) return false;
    int cur = Effective(p), n = cur;
    for (int k = 1; k <= LOOKS + 1; k++) { int c = (cur + 1 + k) % (LOOKS + 1) - 1; if (Available(p, c)) { n = c; break; } }
    s_look = n;
    int col = n >= 0 ? kColour[n] : 0xC8C8C8;
    float x = PosX(p), y = PosY(p) - 8;
    FxGlow(x, y, 14, 18, col, 0);
    FxRing(x, y, 4, 18, 20, col, 0);
    FxSparks(x, y, 16, 1.8f, 24, col, 0, 0.02f);
    Log("GIRL: look %d (%s)", n, n >= 0 ? kSprite[n] : "own body");
    return true;
}

// every step of the player character (any race): the body sprite shows the chosen look. Only the race's own body,
// the human body a Girl gets from SetUp_Human, or a girl look are replaced (polymorphs, corpses etc. are left alone).
static void Body(void* p) {
    int look = Effective(p);
    int native = (int)GGetReal(35, 24, s_race, -1);
    static int human = -2; if (human == -2) human = (int)GGetReal(35, 24, 1, -1);
    int want = look >= 0 ? SprOf(look) : native; if (want < 0) return;
    for (int slot : {V_SPRITE, V_RACESPRITE}) {
        RValue* v = InstVar(p, slot);
        if (!v || (v->kind & 0xFFFFFF) != VALUE_REAL) continue;
        int cur = (int)v->real;
        if (cur != want && (LookOfSprite(cur) >= 0 || cur == native || (s_race == 45 && cur == human))) v->real = want;
    }
}
void* GirlPlayer() { return Player(); }   // the player character, whatever its classes
void GirlPlayerStep(void* p) {
    RValue* c = InstVar(p, 485);
    if (!c || (c->kind & 0xFFFFFF) != VALUE_ARRAY || !c->arr || c->arr->numRows < 1 || c->arr->rows[0].length < 1) return;
    s_player = p; s_playerId = *(int*)((char*)p + 0x78); s_race = (int)c->arr->rows[0].arr[0].real;
    extern void GirlKeysTick(); GirlKeysTick();   // the bound keys (girlkeys.cpp)
    extern void AutoCastTick(void*); AutoCastTick(p);   // automatic spells, cast sequence (autocast.cpp)
    if (s_player) Body(p);
}

// the Girl race is free: RaceUnlocked[45] (global 163, read from settings.ini) is set at every chance we get
void GirlUnlock() {
    extern RValue* GlobalSlot(int); RValue* r = GlobalSlot(163);
    if (!r || (r->kind & 0xFFFFFF) != VALUE_ARRAY || !r->arr || r->arr->numRows < 1) return;
    ArrayRow* row = &r->arr->rows[0];
    if (row->length > 45 && (row->arr[45].kind & 0xFFFFFF) == VALUE_REAL && row->arr[45].real == 0) { row->arr[45].real = 1; Log("GIRL: race unlocked"); }
}

bool GirlGearToggle() {
    void* p = Player(); if (!p) return false;
    s_gear = !s_gear;
    FxSparks(PosX(p), PosY(p) - 8, s_gear ? 10 : 5, 1.4f, 18, s_gear ? 0xC8C8C8 : 0xB48CF0, 0, 0.03f);
    Log("GIRL: show equipment %s", s_gear ? "on" : "off");
    return true;
}
int GirlLook() { return s_look; }
void GirlReset() { s_look = -1; s_gear = false; s_player = nullptr; }
// "Look2": -1 = own body (the older "Look" key meant the plain girl by default: not read)
void GirlSave(const char* ini) { char b[16]; snprintf(b, sizeof b, "%d %d", s_look, s_gear ? 1 : 0); WritePrivateProfileStringA("Girl", "Look2", b, ini); }
void GirlLoad(const char* ini) {
    char b[16] = "-1 0"; GetPrivateProfileStringA("Girl", "Look2", "-1 0", b, sizeof b, ini); int l = -1, g = 0; sscanf(b, "%d %d", &l, &g);
    s_look = l >= -1 && l < LOOKS ? l : -1; s_gear = g != 0;
}

// The body and everything worn on it are drawn by Body Draw (gml_Object_Body_Draw_0), which walks EquipmentList.
// With Show Equipment off, EquipmentList answers "nothing" while a girl's body is being drawn, so only her outfit
// shows. (DrawBodyEquipment is the inventory paper doll: left alone.)
typedef void (__cdecl* EventFn)(void* self, void* other);
static EventFn o_BodyDraw; static void* s_drawing;
static GmlScript o_EquipmentList;
static bool HideGear(void* inst) {
    if (s_gear || !inst) return false;
    RValue* v = InstVar(inst, V_SPRITE);
    return v && (v->kind & 0xFFFFFF) == VALUE_REAL && LookOfSprite(v->real) >= 0;
}
static void __cdecl h_BodyDraw(void* self, void* other) { void* was = s_drawing; s_drawing = HideGear(self) ? self : nullptr; o_BodyDraw(self, other); s_drawing = was; }
static RValue* __cdecl h_EquipmentList(void* self, void* other, RValue* res, int argc, RValue** args) {
    if (s_drawing && res) { static int n; if (n++ < 2) Log("GIRL: equipment hidden while drawing the body"); res->kind = VALUE_REAL; res->real = 0; return res; }
    return o_EquipmentList(self, other, res, argc, args);
}
// Character creation shows each race through a pixel cache that DataInitialiser fills at start-up, one race per
// step, for races 0..32 only (the loop compares RaceCacheCounter against a shared constant -33.0): the Girl race
// (45) got an empty tile. Both uses of that constant in the loop (the loop itself and the loading-screen check)
// are pointed at our own -46.0, so races up to 45 are cached (races without the "playable" flag, field 23, skip).
static double s_raceCacheEnd = -46.0;
static void PatchRaceCache() {
    static const uintptr_t sites[] = {0xA667C0, 0xC31C54};   // addsd xmm0, qword ptr [0x119c898]
    static const unsigned char op[4] = {0xf2, 0x0f, 0x58, 0x05};
    uint32_t c33 = (uint32_t)(g_base + 0x119C898 - 0x400000);   // absolute operands are relocated with the image
    for (uintptr_t va : sites) { unsigned char* p = (unsigned char*)(g_base + va - 0x400000);
        if (memcmp(p, op, 4) || *(uint32_t*)(p + 4) != c33 || *(double*)(uintptr_t)c33 != -33.0) { Log("GIRL: race cache loop not recognised -> left alone"); return; } }
    for (uintptr_t va : sites) {
        unsigned char* p = (unsigned char*)(g_base + va - 0x400000); DWORD old;
        VirtualProtect(p, 8, PAGE_EXECUTE_READWRITE, &old);
        *(uint32_t*)(p + 4) = (uint32_t)(uintptr_t)&s_raceCacheEnd;
        VirtualProtect(p, 8, old, &old); FlushInstructionCache(GetCurrentProcess(), p, 8);
    }
    Log("GIRL: race cache covers races 0..45");
}
static GmlScript o_Get16;
static RValue* __cdecl h_Get16(void* self, void* other, RValue* res, int argc, RValue** args) {
    if (argc > 0 && args[0] && (args[0]->kind & 0xFFFFFF) == VALUE_REAL && LookOfSprite(args[0]->real) >= 0) {
        static int n; if (n++ < 3) Log("GIRL: race preview cached for sprite %g", args[0]->real); }
    return o_Get16(self, other, res, argc, args);
}
void GirlInit() {
    PatchRaceCache();
    { extern void GirlKeysInit(); GirlKeysInit(); }
    { extern void SfxInit(); SfxInit(); }
    if (void* g = FindScript("gml_Script_Get16x16Pixel")) { if (MH_CreateHook(g, (void*)h_Get16, (void**)&o_Get16) == MH_OK) MH_EnableHook(g); }
    void* a = FindScript("gml_Object_Body_Draw_0"); void* b = FindScript("gml_Script_EquipmentList");
    bool ok = a && b && MH_CreateHook(a, (void*)h_BodyDraw, (void**)&o_BodyDraw) == MH_OK && MH_CreateHook(b, (void*)h_EquipmentList, (void**)&o_EquipmentList) == MH_OK
        && MH_EnableHook(a) == MH_OK && MH_EnableHook(b) == MH_OK;
    Log("GIRL: body/equipment draw hooks %s", ok ? "ok" : "unavailable (armour drawn over girls)");
}

// a character created while the race row pointed at a missing set-up script (first girl-race build) has race 0:
// give it the Girl race properly (the game's ReplaceClassSlot runs the set-up and the race abilities)
void GirlRepair(void* p) {
    RValue* v = p ? InstVar(p, 485) : nullptr;
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr || v->arr->numRows < 1) return;
    ArrayRow* row = &v->arr->rows[0];
    if (row->length < 1 || (row->arr[0].kind & 0xFFFFFF) != VALUE_REAL || row->arr[0].real != 0) return;
    extern GmlScript ReplaceClassSlotFn(); GmlScript rcs = ReplaceClassSlotFn();
    if (!rcs || GGetReal(35, 24, 45, -1) < 0) return;
    RValue a[4] = {}, r = {}; RValue* aa[4]; double val[4] = {(double)*(int*)((char*)p + 0x78), 45, 0, 1};
    for (int i = 0; i < 4; i++) { a[i].kind = VALUE_REAL; a[i].real = val[i]; aa[i] = &a[i]; }
    rcs(p, p, &r, 4, aa);
    Log("GIRL: character with race 0 repaired -> Girl race (now %g)", row->arr[0].real);
}
