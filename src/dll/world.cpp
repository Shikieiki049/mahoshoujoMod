// DredMod: what the custom spells need to know about the world.
//  - registry of every living Character (refreshed from Character Step, so it holds only instances that ran this
//    frame or the previous one): position, team, health
//  - enemies of the player in a radius, nearest enemy
//  - DealDamage / DealHeal through the game's own Damage / Heal scripts (armour, numbers, kills, AI aggro stay vanilla)
#include "gml.h"
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <initializer_list>

RValue* InstVar(void* inst, int slot);
int InstId(void* inst);
void* PlayerInst();
enum { V_HEALTH = 861, V_HEALTHMAX = 862, V_TEAM = 1580, V_LEADER = 1003 };

struct Ent { int id; void* inst; unsigned frame; bool chr; };   // chr: a Character (not a crate, barrel, pot...)
static Ent s_ent[512];
static int s_n;
static unsigned s_frame;
int ForInstances(int id, void (*fn)(void* inst, void* ctx), void* ctx);
void* FindInstance(int id);
static int s_charObj = -2;
static bool s_iter = true;
// Rebuilt from the runner's own instance list right before every query, so it never holds a destroyed
// instance (a pointer kept across frames can be freed at the end of a frame).
static void Rebuild() {
    if (s_charObj == -2) { extern int AssetIndex(const char*); s_charObj = AssetIndex("Stats"); if (s_charObj < 0) s_charObj = AssetIndex("Character"); Log("WORLD: root object %d (Stats: everything with Health, critters included)", s_charObj); }
    if (s_charObj < 0 || !s_iter) return;   // fallback: what Character Step / Create noted
    s_n = 0;
    int n = ForInstances(s_charObj, [](void* p, void*) {
        if (s_n >= 512) return;
        RValue* h = InstVar(p, V_HEALTH);
        if (h && (h->kind & 0xFFFFFF) == VALUE_REAL) s_ent[s_n++] = {InstId(p), p, s_frame, false};
    }, nullptr);
    if (n < 0) { s_iter = false; Log("WORLD: no instance iterator -> registry from Character Step"); return; }
    // breakables (crates, barrels, pots, chairs...: Furniture and its children) have Health too: never targets
    for (int i = 0; i < s_n; i++) s_ent[i].chr = true;
    static int objs[16], nobj = -1;
    if (nobj < 0) {
        extern int AssetIndex(const char*); nobj = 0;
        // object indices from the data file (research/dump/OBJT.txt), each checked against asset_get_index
        static const struct { const char* n; int idx; } kB[] = {{"Furniture", 78}, {"InvincibleFurniture", 79}, {"Crate", 82}, {"WasteCrate", 84},
            {"Barrel", 90}, {"WasteBarrel", 92}, {"FlowerPot", 93}, {"Jar", 98}, {"Chest", 99}, {"FreeChest", 100}, {"Door", 81}, {"Lever", 80}, {"PowerCrystal", 89}, {"Rubble", 83}};
        char b[512]; int m = 0;
        for (auto& k : kB) { int o = AssetIndex(k.n); m += snprintf(b + m, sizeof b - m, " %s=%d", k.n, o); if (o == k.idx && nobj < 16) objs[nobj++] = o; }
        Log("WORLD: %d breakable object types excluded from targets:%s", nobj, b);
    }
    for (int k = 0; k < nobj; k++)
        ForInstances(objs[k], [](void* p, void*) { for (int i = 0; i < s_n; i++) if (s_ent[i].inst == p) { s_ent[i].chr = false; return; } }, nullptr);
}
void WorldFrame() { s_frame++; }
// fallback registry (only used without the iterator)
void WorldNote(void* inst) {
    if (!inst || s_iter) return;
    int id = InstId(inst);
    for (int i = 0; i < s_n; i++) if (s_ent[i].id == id) { s_ent[i].inst = inst; s_ent[i].frame = s_frame; return; }
    for (int i = 0; i < s_n; i++) if (s_frame - s_ent[i].frame > 3) { s_ent[i] = {id, inst, s_frame, true}; return; }
    if (s_n < 512) s_ent[s_n++] = {id, inst, s_frame, true};
}
static bool Fresh(const Ent& e) { return s_iter || s_frame - e.frame <= 1; }
// the living instance with this id, looked up in the runner (never a stale pointer)
void* WorldInst(int id) {
    if (id < 100000) return nullptr;   // instance ids only (smaller values are object indices / keywords)
    if (s_charObj == -2) Rebuild();   // resolves the root object once
    if (s_iter && s_charObj >= 0) {
        void* p = FindInstance(id);
        if (!p) return nullptr;
        RValue* h = InstVar(p, V_HEALTH);
        return h && (h->kind & 0xFFFFFF) == VALUE_REAL ? p : nullptr;
    }
    for (int i = 0; i < s_n; i++) if (s_ent[i].id == id && Fresh(s_ent[i])) return s_ent[i].inst;
    return nullptr;
}
double WorldReal(void* inst, int slot, double def) {
    RValue* r = inst ? InstVar(inst, slot) : nullptr;
    return r && (r->kind & 0xFFFFFF) == VALUE_REAL ? r->real : def;
}
float PosX(void* inst) { return *(float*)((char*)inst + 0xB4); }
float PosY(void* inst) { return *(float*)((char*)inst + 0xB8); }
double TeamOf(void* inst) { return WorldReal(inst, V_TEAM, -1); }
bool Alive(void* inst) { return inst && WorldReal(inst, V_HEALTH, 0) > 0; }
// hostile to the player: different team than the player (team values are the game's own)
bool IsEnemy(void* inst) {
    void* p = PlayerInst();
    if (!p || !inst || inst == p || !Alive(inst)) return false;
    return TeamOf(inst) != TeamOf(p);
}
bool IsAlly(void* inst) {
    void* p = PlayerInst();
    return p && inst && Alive(inst) && TeamOf(inst) == TeamOf(p);
}
// fills out[] with living enemies within r of (x, y); returns the count
int EnemiesNear(float x, float y, float r, void** out, int max) {
    Rebuild();
    int n = 0;
    for (int i = 0; i < s_n && n < max; i++) {
        if (!Fresh(s_ent[i])) continue;
        void* e = s_ent[i].inst;
        if (!s_ent[i].chr || !IsEnemy(e)) continue;
        float dx = PosX(e) - x, dy = PosY(e) - y;
        if (dx * dx + dy * dy <= r * r) out[n++] = e;
    }
    return n;
}
int AlliesNear(float x, float y, float r, void** out, int max) {
    Rebuild();
    int n = 0;
    for (int i = 0; i < s_n && n < max; i++) {
        if (!Fresh(s_ent[i])) continue;
        void* e = s_ent[i].inst;
        if (!IsAlly(e)) continue;
        float dx = PosX(e) - x, dy = PosY(e) - y;
        if (dx * dx + dy * dy <= r * r) out[n++] = e;
    }
    return n;
}
void* NearestEnemy(float x, float y, float r) {
    Rebuild();
    void* best = nullptr; float bd = r * r;
    for (int i = 0; i < s_n; i++) {
        if (!Fresh(s_ent[i]) || !s_ent[i].chr || !IsEnemy(s_ent[i].inst)) continue;
        float dx = PosX(s_ent[i].inst) - x, dy = PosY(s_ent[i].inst) - y, d = dx * dx + dy * dy;
        if (d <= bd) { bd = d; best = s_ent[i].inst; }
    }
    return best;
}
int WorldCount() { Rebuild(); int n = 0; for (int i = 0; i < s_n; i++) if (Fresh(s_ent[i])) n++; return n; }
void WorldLog() {
    Rebuild();
    void* p = PlayerInst();
    for (int i = 0; i < s_n; i++) if (Fresh(s_ent[i])) {
        void* e = s_ent[i].inst;
        Log("WORLD: id %d %s%s at %.0f,%.0f team %g leader %g hp %g/%g", s_ent[i].id, e == p ? "(player)" : IsEnemy(e) ? "enemy" : "ally", s_ent[i].chr ? "" : " (object)",
            PosX(e), PosY(e), TeamOf(e), WorldReal(e, V_LEADER, -9), WorldReal(e, V_HEALTH, -1), WorldReal(e, V_HEALTHMAX, -1));
    }
}

// Damage(attackerId, targetId, amount, type, sourceString, dir, knock): a "direct hit" with a unique source so
// HasBeenHit does not swallow repeated hits. The source is registered as a spell instance, so the ENG bonus and
// the witch multipliers apply exactly as for the vanilla-based spells.
void NoteSpellInstance(int id);
void DealDamage(void* attacker, void* target, double amount, int type) {
    static GmlScript dmg = (GmlScript)FindScript("gml_Script_Damage");
    if (!dmg || !attacker || !target || amount <= 0) return;
    static int serial = 0; int src = 7000000 + (serial++ % 1000000);
    NoteSpellInstance(src);
    RValue a[7] = {}, res = {};
    a[0].real = InstId(attacker); a[1].real = InstId(target); a[2].real = amount; a[3].real = type; a[5].real = 0; a[6].real = 0;
    for (int k = 0; k < 7; k++) a[k].kind = VALUE_REAL;
    char sb[16]; snprintf(sb, sizeof sb, "%d", src); SetStr(&a[4], sb);
    RValue* args[7] = {&a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6]};
    dmg(attacker, attacker, &res, 7, args);
    FreeValue(&a[4]);
}
void DealHeal(void* healer, void* target, double amount) {
    static GmlScript heal = (GmlScript)FindScript("gml_Script_Heal");
    if (!heal || !healer || !target || amount <= 0) return;
    RValue a[3] = {}, res = {};
    a[0].real = InstId(healer); a[1].real = InstId(target); a[2].real = amount;
    for (auto& v : a) v.kind = VALUE_REAL;
    RValue* args[3] = {&a[0], &a[1], &a[2]};
    heal(healer, healer, &res, 3, args);
}

// ---- line of sight: the game's own RaycastVision(x0, y0, x1, y1) (what the AI uses to see the player) ----
// Its value (los autotest): the segment's length when nothing is in the way, -(distance to the wall) when a wall
// stops it. Points are room pixels; characters are checked at their chest (6 px above their feet).
double LosRaw(float x0, float y0, float x1, float y1) {
    static GmlScript rv = (GmlScript)FindScript("gml_Script_RaycastVision");
    void* p = PlayerInst();
    if (!rv || !p) return 1e9;
    RValue a[4] = {}, r = {}; RValue* aa[4];
    float v[4] = {x0, y0, x1, y1};
    for (int i = 0; i < 4; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; }
    rv(p, p, &r, 4, aa);
    double out = (r.kind & 0xFFFFFF) == VALUE_REAL || (r.kind & 0xFFFFFF) == 13 ? r.real : 1e9;
    FreeValue(&r);
    return out;
}
bool LosClear(float x0, float y0, float x1, float y1) { return LosRaw(x0, y0, x1, y1) >= 0; }
// how far a line from (x0,y0) toward (x1,y1) gets before a wall (the full length when clear)
float LosDist(float x0, float y0, float x1, float y1) {
    double r = LosRaw(x0, y0, x1, y1), L = sqrt((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
    return r >= 0 ? (float)L : (float)(-r < L ? -r : L);
}
bool LosTo(float x, float y, void* inst) { return LosClear(x, y - 6, PosX(inst), PosY(inst) - 6); }
// the nearest enemy that can be seen from (x, y)
void* NearestVisibleEnemy(float x, float y, float r) {
    Rebuild();
    struct C { void* e; float d; } c[64]; int n = 0;
    for (int i = 0; i < s_n && n < 64; i++) {
        if (!Fresh(s_ent[i]) || !s_ent[i].chr || !IsEnemy(s_ent[i].inst)) continue;
        float dx = PosX(s_ent[i].inst) - x, dy = PosY(s_ent[i].inst) - y, d = dx * dx + dy * dy;
        if (d <= r * r) c[n++] = {s_ent[i].inst, d};
    }
    for (int k = 0; k < n; k++) {   // nearest first, the first one in sight wins
        int b = k; for (int j = k + 1; j < n; j++) if (c[j].d < c[b].d) b = j;
        C t = c[k]; c[k] = c[b]; c[b] = t;
        if (LosTo(x, y, c[k].e)) return c[k].e;
    }
    return nullptr;
}
