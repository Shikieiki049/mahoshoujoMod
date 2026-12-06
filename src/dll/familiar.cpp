// DredMod: familiars. A familiar is a vanilla critter (made by the game's own Create* script, so it moves,
// fights and dies like any creature) that is put on the player's team, gets the player as Owner, is scaled
// with the player's level, and is drawn with our own sprite (Soul Draw hook) instead of the critter's.
// Each kind has a passive (Yuuno heals, Arf paralyses, the choir weakens, Clara dolls stall, Kyubey refunds).
#include "gml.h"
#include "MinHook.h"
#include "status.h"
#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

RValue* InstVar(void* inst, int slot);
int InstId(void* inst);
void* PlayerInst();
void* WorldInst(int id);
float PosX(void* inst); float PosY(void* inst);
bool IsEnemy(void* inst);
int EnemiesNear(float x, float y, float r, void** out, int max);
double WorldReal(void* inst, int slot, double def);
void DealHeal(void* healer, void* target, double amount);
void MagicAddEnergyPct(void* p, double pct);
bool MagicWitchRace();
bool PlayerOwnsClass(int id);
int ModClassId(int which);
extern int NanohaSprite(const char* name);
extern void DrawSpriteExt(void* self, int spr, int sub, double x, double y, double xs, double ys, double rot, int col, double alpha);
extern bool DrawSpriteAvailable();
enum { V_HEALTH = 861, V_HEALTHMAX = 862, V_TEAM = 1580, V_OWNER = 1180, V_LEVEL = 1016, V_INT = 944, V_ENG = 710 };
enum { K_KYUBEY, K_YUUNO, K_ARF, K_CHOIR, K_CLARA, K_ORCHESTRA, K_COUNT };
static const char* kSpr[K_COUNT] = {"mgfam_kyubey", "mgfam_yuuno", "mgfam_arf", "mgfam_choir", "mgfam_clara", "mgfam_orchestra"};
static const char* kMake[K_COUNT] = {"gml_Script_CreateRat", "gml_Script_CreateFairy", "gml_Script_CreateCrab", "gml_Script_CreateWisp", "gml_Script_CreateSlimling", "gml_Script_CreateWisp"};
static const char* kName[K_COUNT] = {"Kyubey", "Yuuno", "Arf", "Choir", "Clara", "Orchestra"};
static const double kHpMul[K_COUNT] = {0.6, 0.9, 2.0, 0.8, 1.0, 1.15};

struct Fam { int id; int kind; bool strong; float lx, ly; int facing, moving; double lastHp, maxHp, baseHp; };
static Fam s_fam[16]; static int s_n;
static int s_spr[K_COUNT]; static bool s_sprOk;
static unsigned s_tick;

static int KindFor(int ability) {
    // the classes the player owns decide the kind: advanced classes first, then branches
    int kg = ModClassId(2), hl = ModClassId(3), dh = ModClassId(1), na = ModClassId(4), md = ModClassId(5), hm = ModClassId(6), ft = ModClassId(7);
    int syk = ModClassId(10), okv = ModClassId(11), env = ModClassId(12);
    if (ability == 325 || ability == 330) return K_CLARA;
    if (ability == 328) return K_CHOIR;
    if (ability == 384) return K_ORCHESTRA;
    if ((okv > 0 && PlayerOwnsClass(okv)) || (env > 0 && PlayerOwnsClass(env))) return K_ORCHESTRA;
    if (kg > 0 && PlayerOwnsClass(kg)) return K_CHOIR;
    if ((hl > 0 && PlayerOwnsClass(hl)) || (dh > 0 && PlayerOwnsClass(dh))) return K_CLARA;
    if (syk > 0 && PlayerOwnsClass(syk)) return K_ORCHESTRA;
    if (na > 0 && PlayerOwnsClass(na)) return K_YUUNO;
    if (ft > 0 && PlayerOwnsClass(ft)) return K_ARF;
    if (md > 0 && PlayerOwnsClass(md)) return K_CHOIR;
    if (hm > 0 && PlayerOwnsClass(hm)) return K_CLARA;
    return K_KYUBEY;
}
static Fam* Find(void* inst) {
    if (!inst || !s_n) return nullptr;
    int id = InstId(inst);
    for (int i = 0; i < s_n; i++) if (s_fam[i].id == id) return &s_fam[i];
    return nullptr;
}
static void SetR(void* p, int slot, double v) { RValue* r = InstVar(p, slot); if (r) { if ((r->kind & 0xFFFFFF) != VALUE_REAL) FreeValue(r); r->kind = VALUE_REAL; r->real = v; } }

// summons up to `count` familiars, never more than `cap` alive from this ability family (all familiars: 8)
int FamiliarSummon(int ability, int count, int cap, bool strong) {
    void* p = PlayerInst();
    if (!p) return 0;
    if (MagicWitchRace()) cap++;                       // Lord of Familiars
    int kind = KindFor(ability), made = 0;
    static GmlScript make[K_COUNT];
    if (!make[kind]) make[kind] = (GmlScript)FindScript(kMake[kind]);
    if (!make[kind]) { Log("FAMILIAR: %s missing", kMake[kind]); return 0; }
    float px = PosX(p), py = PosY(p);
    for (int k = 0; k < count; k++) {
        int alive = 0; for (int i = 0; i < s_n; i++) if (s_fam[i].kind == kind) alive++;
        if (alive >= cap || s_n >= 8) break;
        RValue a[2] = {}, res = {};
        a[0].kind = a[1].kind = VALUE_REAL; a[0].real = px + (k % 2 ? 14 : -14); a[1].real = py + (k / 2) * 6;
        RValue* args[2] = {&a[0], &a[1]};
        make[kind](p, p, &res, 2, args);
        if ((res.kind & 0xFFFFFF) != VALUE_REAL) continue;
        void* f = WorldInst((int)res.real);
        if (!f) continue;
        // allegiance and strength
        SetR(f, V_TEAM, WorldReal(p, V_TEAM, 0));
        SetR(f, V_OWNER, InstId(p));
        double lvl = WorldReal(p, V_LEVEL, 1);
        SetR(f, V_LEVEL, lvl);
        SetR(f, V_INT, WorldReal(p, V_INT, 5) * (strong ? 0.8 : 0.5));
        // toughness scales with the player's level. The critter's code keeps recomputing its own HealthMax (and
        // rescales Health with it), so its health stays vanilla and the damage it takes is scaled down instead.
        extern double KitFamiliarHpMul();
        double hp = (10 + lvl * 4) * kHpMul[kind] * (strong ? 1.5 : 1) * KitFamiliarHpMul();   // Nest of Familiars
        double base = WorldReal(f, V_HEALTHMAX, 1), cur = WorldReal(f, V_HEALTH, 1); if (cur > base) base = cur; if (base < 1) base = 1;
        s_fam[s_n++] = {InstId(f), kind, strong, PosX(f), PosY(f), 1, 0, cur, hp, base};
        made++;
        DLog("FAMILIAR: %s id %d (hp %.0f, team %g)", kName[kind], InstId(f), hp, WorldReal(f, V_TEAM, -9));
    }
    return made;
}

void FamiliarTick() {
    s_tick++;
    void* p = PlayerInst();
    int j = 0;
    for (int i = 0; i < s_n; i++) {
        Fam& f = s_fam[i];
        void* in = WorldInst(f.id);
        double hp = in ? WorldReal(in, V_HEALTH, 0) : 0;
        if (!in || hp <= 0) {
            if (f.kind == K_KYUBEY && p) { MagicAddEnergyPct(p, 20); DLog("FAMILIAR: Kyubey's contract -> +20%% energy"); }
            DLog("FAMILIAR: %s %d gone", kName[f.kind], f.id);
            if (in || f.lastHp < f.baseHp * 0.5) { extern void KitOnFamiliarDeath(float, float); KitOnFamiliarDeath(f.lx, f.ly); }   // Nest of Familiars
            continue;
        }
        f.lastHp = hp;
        float x = PosX(in), y = PosY(in);
        float dx = x - f.lx, dy = y - f.ly;
        if (fabsf(dx) > 0.05f) f.facing = dx > 0 ? 1 : -1;
        f.moving = (fabsf(dx) + fabsf(dy) > 0.1f) ? 8 : (f.moving > 0 ? f.moving - 1 : 0);
        f.lx = x; f.ly = y;
        // Yuuno: Healing Wind, 5% of the owner's health every 5 s
        if (f.kind == K_YUUNO && p && s_tick % 300 == (unsigned)(f.id % 300)) DealHeal(in, p, WorldReal(p, V_HEALTHMAX, 0) * 0.05);
        // Orchestra: floating musical notes around the accompanist
        if (f.kind == K_ORCHESTRA && s_tick % 36 == (unsigned)(f.id % 36)) {
            extern void FxPart(int, float, float, float, float, int, float, int, int, float);
            FxPart(4, x, y - 14, 0, -0.35f, 28, 0.85f, (s_tick / 36) & 1 ? 0x46D7FF : 0xFFE664, 0, 0);
        }
        s_fam[j++] = f;
    }
    s_n = j;
}
// Damage hook helpers
// multiplier for damage dealt by attacker (familiar) to target
double FamiliarDamageMul(int attackerId, void* target) {
    double m = 1;
    int tid = target ? InstId(target) : -1;
    for (int i = 0; i < s_n; i++) {
        if (s_fam[i].id == tid) {   // familiar toughness: its real (vanilla) maximum vs the scaled one
            double cur = WorldReal(target, V_HEALTHMAX, 0);
            if (cur > 0 && cur < s_fam[i].maxHp) m *= cur / s_fam[i].maxHp;
        }
        if (s_fam[i].id == attackerId) {
            if (MagicWitchRace()) m *= 1.25;
            void* src = WorldInst(attackerId);
            if (target && src) {
                if (s_fam[i].kind == K_ARF && rand() % 4 == 0) StatusApply(ST_PARALYZE, target, src, 30, 0);
                if (s_fam[i].kind == K_CLARA) StatusApply(ST_TIMESTOP, target, src, 20, 0);
                if (s_fam[i].kind == K_ORCHESTRA) StatusApply(ST_SLOW, target, src, 90, 0.75);
            }
        }
        // the choir / orchestra weakens enemies around it
        if ((s_fam[i].kind == K_CHOIR || s_fam[i].kind == K_ORCHESTRA) && target && IsEnemy(target)) {
            void* c = WorldInst(s_fam[i].id);
            float rad = s_fam[i].kind == K_ORCHESTRA ? 64.f : 48.f;
            if (c) { float dx = PosX(c) - PosX(target), dy = PosY(c) - PosY(target); if (dx * dx + dy * dy < rad * rad) m *= s_fam[i].kind == K_ORCHESTRA ? 1.08 : 1.1; }
        }
    }
    return m;
}
int FamiliarCount() { return s_n; }
void FamiliarReset() { s_n = 0; }

// ---- drawing: our sprite instead of the critter's ----
typedef void (__cdecl* EvFn)(void* self, void* other);
static EvFn o_SoulDraw;
// The vanilla draw (DrawParent_Draw_0, reached through Soul_Draw) handles water (Sunken), height (Z), the
// shadow and hit flashes from the instance's Sprite / Frame variables: we lend it our sprite and frame for
// the call and put the critter's back afterwards, so its own Step keeps working with its own values.
enum { V_SPRITE = 1496, V_FRAME = 800 };
static void __cdecl h_SoulDraw(void* self, void* other) {
    Fam* f = s_sprOk ? Find(self) : nullptr;
    RValue* vs = f ? InstVar(self, V_SPRITE) : nullptr; RValue* vf = f ? InstVar(self, V_FRAME) : nullptr;
    if (!f || s_spr[f->kind] < 0 || !vs || !vf) { o_SoulDraw(self, other); return; }
    RValue os = *vs, of = *vf;   // plain copies: put back untouched below
    int frame = f->moving ? 2 + (s_tick / 8) % 2 : (s_tick / 24) % 2;
    vs->kind = VALUE_REAL; vs->real = s_spr[f->kind];
    vf->kind = VALUE_REAL; vf->real = frame;
    o_SoulDraw(self, other);
    *vs = os; *vf = of;
}
// The water reflections are drawn by World's Draw Begin from every instance's Sprite / Frame: lend the
// familiars our sprite for that event as well, or their reflection shows the critter.
static EvFn o_WorldDraw72;
static void __cdecl h_WorldDraw72(void* self, void* other) {
    if (!s_sprOk || !s_n) { o_WorldDraw72(self, other); return; }
    struct Keep { RValue* vs; RValue* vf; RValue s, f; } keep[16]; int nk = 0;
    for (int i = 0; i < s_n && nk < 16; i++) {
        void* in = WorldInst(s_fam[i].id); if (!in || s_spr[s_fam[i].kind] < 0) continue;
        RValue* vs = InstVar(in, V_SPRITE); RValue* vf = InstVar(in, V_FRAME); if (!vs || !vf) continue;
        keep[nk++] = {vs, vf, *vs, *vf};
        int frame = s_fam[i].moving ? 2 + (s_tick / 8) % 2 : (s_tick / 24) % 2;
        vs->kind = VALUE_REAL; vs->real = s_spr[s_fam[i].kind]; vf->kind = VALUE_REAL; vf->real = frame;
    }
    o_WorldDraw72(self, other);
    for (int i = 0; i < nk; i++) { *keep[i].vs = keep[i].s; *keep[i].vf = keep[i].f; }
}
void FamiliarInit() {
    int miss = 0;
    for (int k = 0; k < K_COUNT; k++) { s_spr[k] = NanohaSprite(kSpr[k]); miss += s_spr[k] < 0; }
    s_sprOk = !miss && DrawSpriteAvailable();
    void* d = FindScript("gml_Object_Soul_Draw_0");
    if (!s_sprOk || !d || MH_CreateHook(d, (void*)h_SoulDraw, (void**)&o_SoulDraw) != MH_OK || MH_EnableHook(d) != MH_OK) {
        s_sprOk = false; Log("FAMILIAR: own sprites unavailable (%d missing) -> familiars keep the critter look", miss); return;
    }
    Log("FAMILIAR: sprites ok (%d..%d)", s_spr[0], s_spr[K_COUNT - 1]);
    void* w = FindScript("gml_Object_World_Draw_72");
    if (w && MH_CreateHook(w, (void*)h_WorldDraw72, (void**)&o_WorldDraw72) == MH_OK && MH_EnableHook(w) == MH_OK) Log("FAMILIAR: reflections use the familiar sprites");
    else Log("FAMILIAR: World Draw Begin hook failed -> reflections keep the critter look");
}

// March of the Nutcracker (kits.cpp): the Clara Dolls move faster and keep up with the player
void FamiliarMarch(double speed, int frame) {
    void* p = PlayerInst(); if (!p) return;
    float px = PosX(p), py = PosY(p);
    for (int i = 0; i < s_n; i++) {
        if (s_fam[i].kind != K_CLARA) continue;
        void* in = WorldInst(s_fam[i].id); if (!in) continue;
        RValue* tf = InstVar(in, 1210); if (tf) { if ((tf->kind & 0xFFFFFF) != VALUE_REAL) FreeValue(tf); tf->kind = VALUE_REAL; tf->real = speed; }
        float x = PosX(in), y = PosY(in), dx = px - x, dy = py - y, d = sqrtf(dx * dx + dy * dy);
        if (d > 6 * 16) { *(float*)((char*)in + 0xB4) = x + dx / d * 1.2f; *(float*)((char*)in + 0xB8) = y + dy / d * 1.2f; }
        if (frame % 20 == i % 20) { extern void FxPart(int, float, float, float, float, int, float, int, int, float); FxPart(4, x, y - 18, 0, -0.5f, 30, 0.8f, (frame / 20) & 1 ? 0xFFFFFF : 0x3C3CC8, 0, 0); }
    }
}
