// DredMod Endless Spire: Single-room & Big-room Arena builder, wave spawner, 16 Elite Affixes & Bosses.
#include "spire.h"
#include "gml.h"
#include "status.h"
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <functional>

extern void* FindScript(const char* name);
RValue* InstVar(void* inst, int slot);
RValue* GlobalSlot(int slot);
int InstId(void* inst);
void* PlayerInst();
void* WorldInst(int id);
void* FindInstance(int id);
int ForInstances(int id, void (*fn)(void* inst, void* ctx), void* ctx);
float PosX(void* inst); float PosY(void* inst);
bool IsEnemy(void* inst); bool Alive(void* inst);
double WorldReal(void* inst, int slot, double def);
void DealDamage(void* attacker, void* target, double amount, int type);
void DealHeal(void* healer, void* target, double amount);
int InstanceCreate(void* self, double x, double y, int objIndex);
static int MakeObj(double x, double y, int objIndex) { return InstanceCreate(PlayerInst(), x, y, objIndex); }
int AssetIndex(const char* name);
int NanohaSprite(const char* name);
void DrawSpriteExt(void* self, int spr, int sub, double x, double y, double xs, double ys, double rot, int col, double alpha);
bool DrawSpriteAvailable();
void FxRing(float x, float y, float r0, float r1, int dur, int col, int delay);
void FxGlow(float x, float y, float radius, int dur, int col, int delay);
void FxBeam(float x0, float y0, float x1, float y1, float width, int dur, int col, int delay);
void FxSparks(float x, float y, int n, float speed, int dur, int col, int delay, float grav);
void FxPart(int kind, float x, float y, float vx, float vy, int dur, float scale, int col, int delay, float grav);
void FxCircleAt(int fam, float x, float y, float scale, int dur, int col, bool top, int delay);
int FxFamilyOf(const char* n);
void SfxPlay(const char* name, double gain, double pitch, double vary);
void MagicAddCorruptionPct(double pct);
void MagicAddEnergyPct(void* p, double pct);
bool PlayerOwnsClass(int id);
int NanohaClassId();

enum {
    G_COINS = 44, G_FLOOR = 65, G_FLOOR_DATA = 66, G_FLOOR_FLOODED = 67, G_FLOOR_SLIME = 68,
    G_NEXTZONE = 126, G_WALL_DATA = 199, G_WALL_IDX = 200, G_WALL_VIS = 202,
    G_WATER_CACHE = 207, G_WORLD_DATA = 208, G_WORLD_H = 209, G_WORLD_W = 211,
    V_ATTACK_TARGET = 308, V_BRAIN_REST = 386, V_CHASE_TARGET = 464,
    V_FLOOR_SURFACE = 764, V_FLOOR_SURFS_H = 765, V_FLOOR_SURFS_W = 766,
    V_HEALTH = 861, V_HEALTHMAX = 862, V_RESTING = 1319, V_TEAM = 1580, V_OWNER = 1180, V_LEVEL = 1016,
    V_EXP = 721, V_ENERGY = 698, V_ENERGYMAX = 705, V_ITEMID = 960,
    OBJ_ITEM = 101,
};
enum { PK_STAR, PK_PETAL, PK_FEATHER, PK_BOLT, PK_SHARD };
// BGR colours
enum : int {
    K_RED = 0x3C28E6, K_GOLD = 0x46D7FF, K_PURPLE = 0xD250B4, K_CYAN = 0xFFE650,
    K_ICE = 0xFFDC96, K_GREEN = 0x64E678, K_BOLT = 0x80F0FF, K_INDIGO = 0xC85050,
    K_PINK = 0xC878FF, K_ORANGE = 0x3C96FF, K_WHITE = 0xFFFFFF, K_CRIMSON = 0x3C28C8,
};

static std::vector<SpireElite> s_tracked;
static std::vector<SpireWaveSpawn> s_spawns;
static std::vector<int> s_arenaProps;   // torches, chests, traps, peddlers created by us
static int s_tick;
static int s_warcryActive;              // frames remaining while any Warcry elite lives
static float s_timeWarpX, s_timeWarpY;
static int s_timeWarpFrames;

static void SetR(void* inst, int slot, double v) {
    if (!inst) return;
    RValue* r = InstVar(inst, slot);
    if (r) { if ((r->kind & 0xFFFFFF) != VALUE_REAL) FreeValue(r); r->kind = VALUE_REAL; r->real = v; }
}
static void SetPos(void* inst, float x, float y) {
    if (!inst) return;
    *(float*)((char*)inst + 0xB4) = x;
    *(float*)((char*)inst + 0xB8) = y;
}
static float RndF(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }

const char* SpireBiomeName(int biome) {
    static const char* kN[BM_COUNT] = {
        "古堡地牢", "幽暗洞窟", "锻造工坊", "古代水厂", "地下水道", "能源实验室", "魔女结界"
    };
    return biome >= 0 && biome < BM_COUNT ? kN[biome] : "未知区域";
}

const char* SpireAffixName(int af) {
    static const char* kA[AF_COUNT] = {
        "狂暴", "坚壁", "吸血", "迅捷", "寒霜", "分裂",
        "雷鸣电弧", "重力漩涡", "相位闪烁", "弹幕万花筒", "荆棘反甲", "复仇之魂",
        "战吼统领", "时间扭曲", "镜像分身", "魔女诅咒"
    };
    return af >= 0 && af < AF_COUNT ? kA[af] : "";
}

static int AffixColor(int af) {
    static const int kC[AF_COUNT] = {
        K_RED, K_GOLD, K_PURPLE, K_CYAN, K_ICE, K_GREEN,
        K_BOLT, K_INDIGO, K_CYAN, K_PINK, K_ORANGE, K_RED,
        K_GOLD, K_PURPLE, K_WHITE, K_CRIMSON
    };
    return af >= 0 && af < AF_COUNT ? kC[af] : K_WHITE;
}

// Biome -> vanilla WallDataToSprite wall id & verified solid DRY Floor_Data tile id (from gml_Script_UpdateFloor!)
// NOTE: Floor_Data 1/2/3 are Water/Slime/Lava! Solid walkable floors are 4..23 (16=stone_smooth, 22=carpet, 14=cavern, etc.)
static void BiomeTiles(int biome, int* wallId, int* pillarId, int* floorId, int* accentFloorId) {
    switch (biome) {
    case BM_CASTLE:          *wallId = 14; *pillarId = 1;  *floorId = 16; *accentFloorId = 22; break; // stone_smooth + carpet
    case BM_CAVERN:          *wallId = 5;  *pillarId = 4;  *floorId = 14; *accentFloorId = 13; break; // cavern_smooth + cavern_rough
    case BM_FORGE:           *wallId = 6;  *pillarId = 7;  *floorId = 21; *accentFloorId = 4;  break; // forge_edged + obsidian
    case BM_WATERWORKS:      *wallId = 8;  *pillarId = 9;  *floorId = 23; *accentFloorId = 5;  break; // waterworks_floor + grate
    case BM_SEWER:           *wallId = 12; *pillarId = 11; *floorId = 9;  *accentFloorId = 18; break; // sewer_tiles + sewer_pipe_floor
    case BM_LAB:             *wallId = 10; *pillarId = 13; *floorId = 10; *accentFloorId = 17; break; // metal_plates + pipe_floor
    case BM_WITCH_LABYRINTH: *wallId = 14; *pillarId = 10; *floorId = 6;  *accentFloorId = 22; break; // hemoslate + crimson carpet
    default:                 *wallId = 1;  *pillarId = 2;  *floorId = 16; *accentFloorId = 20; break;
    }
}

static void* FindWorldObj() {
    static int s_worldObj = -2;
    if (s_worldObj == -2) s_worldObj = AssetIndex("World");
    if (s_worldObj < 0) return nullptr;
    void* found = nullptr;
    ForInstances(s_worldObj, [](void* ins, void* ctx) { if (!*(void**)ctx) *(void**)ctx = ins; }, &found);
    return found;
}

static void CallChangeWall(void* world, int tx, int ty, int wallVal) {
    static GmlScript fn = (GmlScript)FindScript("gml_Script_ChangeWall");
    if (!fn || !world) return;
    RValue a[4] = {}, r = {};
    for (int i = 0; i < 4; i++) a[i].kind = VALUE_REAL;
    a[0].real = tx; a[1].real = ty; a[2].real = wallVal; a[3].real = wallVal > 0 ? 1 : 0;
    RValue* aa[4] = {&a[0], &a[1], &a[2], &a[3]};
    fn(world, world, &r, 4, aa);
    FreeValue(&r);
}

static void RefreshFloorSurfaces(void* world, int tx0, int ty0, int tw, int th) {
    static GmlScript fn = (GmlScript)FindScript("gml_Script_UpdateFloor");
    if (!fn || !world) return;
    RValue* fs = InstVar(world, V_FLOOR_SURFACE);
    if (!fs || (fs->kind & 0xFFFFFF) != VALUE_ARRAY || !fs->arr) return;
    int cx0 = (tx0 - 2) / 80; if (cx0 < 0) cx0 = 0;
    int cx1 = (tx0 + tw + 1) / 80;
    int cy0 = (ty0 - 2) / 80; if (cy0 < 0) cy0 = 0;
    int cy1 = (ty0 + th + 1) / 80;
    int refreshed = 0;
    for (int cx = cx0; cx <= cx1 && cx < fs->arr->numRows; cx++) {
        ArrayRow& row = fs->arr->rows[cx];
        for (int cy = cy0; cy <= cy1 && cy < row.length; cy++) {
            RValue& cell = row.arr[cy];
            if ((cell.kind & 0xFFFFFF) != VALUE_REAL) continue;
            RValue a[3] = {}, r = {};
            for (int i = 0; i < 3; i++) a[i].kind = VALUE_REAL;
            a[0].real = cx; a[1].real = cy; a[2].real = cell.real;
            RValue* aa[3] = {&a[0], &a[1], &a[2]};
            fn(world, world, &r, 3, aa);
            FreeValue(&r);
            refreshed++;
        }
    }
    Log("SPIRE: Refreshed %d FloorSurface chunks for tiles (%d,%d)..(%d,%d)", refreshed, tx0, ty0, tx0 + tw, ty0 + th);
}

static void SetFloorTile(int tx, int ty, int val) {
    // Verified via ChangeWall disassembly: World/Wall/Floor/Water arrays are indexed [tx, ty] (row = tx, col = ty)
    GSetReal(G_FLOOR_DATA, tx, ty, val);
    GSetReal(G_WATER_CACHE, tx, ty, 0);
}

// Completely wipe ALL old vanilla dungeon enemies, furniture, herbs, doors, lights, traps, stairs & loose items
// across the ENTIRE map so our Spire arena is 100% independent with ZERO vanilla leftovers or invisible collisions!
static void ClearEntireDungeonWorld(void* player) {
    int pid = player ? InstId(player) : -1;
    double pTeam = player ? WorldReal(player, V_TEAM, 0) : 0;
    struct ClearCtx { int pid; double pTeam; } ctx = {pid, pTeam};

    // 1. Concrete enemy / character / critter / boss object types (ForInstances does NOT recurse parent objects!)
    static const char* kCharObjs[] = {
        "Character", "MeleeCritter", "CasterCritter", "HelpfulCritter", "Critter",
        "Boss", "Boss_King", "Boss_Smiles", "Boss_Priest", "Statue", "Stats"
    };
    for (const char* oname : kCharObjs) {
        int obj = AssetIndex(oname);
        if (obj < 0) continue;
        ForInstances(obj, [](void* inst, void* c) {
            auto* k = (ClearCtx*)c;
            if (InstId(inst) == k->pid) return;
            double team = WorldReal(inst, V_TEAM, -1);
            if (team == k->pTeam) {
                // Keep allied familiars and bring them cleanly to the arena start
                SetPos(inst, g_spire.startX + RndF(-14, 14), g_spire.startY + RndF(-8, 8));
                return;
            }
            SetPos(inst, 16.f, 16.f);
            SetR(inst, V_HEALTH, 0);
        }, &ctx);
    }

    // 2. Concrete furniture, doors, herbs/mushrooms, lights, stairs, floor hazards & merchant props
    static const char* kPropObjs[] = {
        "Furniture", "InvincibleFurniture", "Lever", "Door", "Crate", "Rubble", "WasteCrate",
        "Anvil", "RockStatue", "Pillar", "Chair", "PowerCrystal", "Barrel", "SideTable",
        "WasteBarrel", "FlowerPot", "Shelf", "Rack", "Workbench", "BanquetTable", "Jar",
        "Chest", "FreeChest",
        "HerbParent", "SpringOnion", "Poppers", "Fizshrum", "HotStalks", "Zestpods", "Yesterday", "DryHaze",
        "LightParent", "FlameLight", "Lamp", "LampPlant", "Torch", "EnergyLight", "SoulBurnFlame",
        "MossPatch", "AcidPuddle", "BloodSpikeFloor", "Debris", "FloorSand", "Stardust_Pile",
        "GemWire", "Trap", "MerchantBag", "Coin",
        "Stairs", "CastleStairs", "Manhole", "SewerManhole", "StairsDown", "EscapeStairs", "LadderUp",
        "Peddler", "QuoozCrafter", "PeddlersMat", "PeddlerSellSpots", "PeddlerMat", "PeddlerTable", "PeddlerJar"
    };
    for (const char* oname : kPropObjs) {
        int obj = AssetIndex(oname);
        if (obj < 0) continue;
        ForInstances(obj, [](void* inst, void* c) {
            (void)c;
            SetPos(inst, 16.f, 16.f);
        }, &ctx);
    }

    // 3. Move all unowned loose floor items to corner (16, 16) — NEVER touch player inventory/equipped items!
    ForInstances(OBJ_ITEM, [](void* inst, void* c) {
        auto* k = (ClearCtx*)c;
        if ((int)WorldReal(inst, V_OWNER, -1) == k->pid) return;
        SetPos(inst, 16.f, 16.f);
    }, &ctx);
    s_arenaProps.clear();
}

// 14 room templates: returns 0=open, 1=pillar wall, 2=accent floor, 3=trap
static int TemplateCell(int tmpl, int lx, int ly, int w, int h) {
    int cx = w / 2, cy = h / 2;
    // Always keep south spawn (cx, h-3) and north portal (cx, 2) clear
    if (abs(lx - cx) <= 2 && (ly <= 3 || ly >= h - 4)) return 0;
    switch (tmpl % 14) {
    case 0: // Open colosseum
        return (abs(lx - cx) <= 3 && abs(ly - cy) <= 2) ? 2 : 0;
    case 1: // 4-Pillar sanctum
        if ((lx == 4 || lx == w - 5) && (ly == 4 || ly == h - 5)) return 1;
        return (abs(lx - cx) <= 2 && abs(ly - cy) <= 1) ? 2 : 0;
    case 2: // Cross carpet / shallow channels
        if ((lx == cx - 4 || lx == cx + 4) && (ly == cy - 2 || ly == cy + 2)) return 1;
        if (lx == cx || ly == cy) return 2;
        return 0;
    case 3: // Hollow ring corridor
        if (abs(lx - cx) == 4 && abs(ly - cy) <= 2 && ly != cy) return 1;
        if (abs(ly - cy) == 3 && abs(lx - cx) <= 3 && lx != cx) return 1;
        return (abs(lx - cx) <= 2 && abs(ly - cy) <= 1) ? 2 : 0;
    case 4: // Twin bridges
        if (ly == cy && (abs(lx - cx) == 1 || abs(lx - cx) == 6)) return 1;
        if (abs(lx - cx) <= 2) return 2;
        return 0;
    case 5: // 4 corner altars
        if ((lx == 3 || lx == w - 4) && (ly == 3 || ly == h - 4)) return 1;
        if (abs(lx - cx) == 3 && abs(ly - cy) == 2) return 2;
        return 0;
    case 6: // Checkerboard pillars
        if (lx >= 4 && lx <= w - 5 && ly >= 4 && ly <= h - 5 && (lx % 4 == 0) && (ly % 3 == 1)) return 1;
        return 0;
    case 7: // Trap matrix
        if ((lx == 5 || lx == w - 6) && (ly == 4 || ly == h - 5)) return 3;
        if (lx == cx && ly == cy) return 2;
        return 0;
    case 8: // Symmetric side cover
        if ((lx == 5 || lx == w - 6) && abs(ly - cy) <= 2 && ly != cy) return 1;
        return (abs(lx - cx) <= 2) ? 2 : 0;
    case 9: // Witch sanctum
        if (abs(lx - cx) == 5 && abs(ly - cy) == 3) return 1;
        if ((lx - cx) * (lx - cx) + (ly - cy) * (ly - cy) <= 16) return 2;
        return 0;
    case 10: // Big team-fight colosseum (28x18+)
        if ((lx == 6 || lx == w - 7 || lx == cx) && (ly == 5 || ly == h - 6)) return 1;
        if ((lx == 10 || lx == w - 11) && ly == cy) return 1;
        if (abs(lx - cx) <= 4 && abs(ly - cy) <= 2) return 2;
        return 0;
    case 11: // Big twin-altar battlefield (30x18+)
        if ((abs(lx - cx) == 7) && abs(ly - cy) <= 2 && ly != cy) return 1;
        if ((abs(lx - cx) == 3) && (ly == 4 || ly == h - 5)) return 1;
        if (ly == cy || abs(lx - cx) == 7) return 2;
        return 0;
    case 12: // Merchant / Forge hall
        if ((lx == 3 || lx == w - 4) && (ly == 3 || ly == h - 4)) return 1;
        if (abs(lx - cx) <= 4 && abs(ly - cy) <= 2) return 2;
        return 0;
    case 13: // Boss throne room
        if ((lx == 5 || lx == w - 6) && (ly == 4 || ly == h - 5 || ly == cy)) return 1;
        if (abs(lx - cx) <= 3 && ly >= 3 && ly <= h - 4) return 2;
        return 0;
    }
    return 0;
}

static SpireElite* FindTracked(int id) {
    for (auto& e : s_tracked) if (e.instId == id) return &e;
    return nullptr;
}

static uint32_t PickAffixes(int count, int act, bool witchBiome) {
    uint32_t mask = 0;
    if (witchBiome && count > 0 && (rand() % 100 < 50)) { mask |= (1u << AF_WITCH_CURSE); count--; }
    int tries = 0;
    while (count > 0 && tries++ < 64) {
        int af = rand() % AF_COUNT;
        if (act == 1 && (af == AF_TIME_WARP || af == AF_MIRAGE)) continue; // save trickiest affixes for Act 2+
        if (!(mask & (1u << af))) { mask |= (1u << af); count--; }
    }
    return mask;
}

static int SpawnOneEnemy(void* player, float x, float y, int tier, uint32_t affixes) {
    int id = -1;
    // Scale level & power by Act, Cleared nodes, Loop, Ascension
    int effFloor = (g_spire.act - 1) * 14 + g_spire.totalCleared + 1;
    double scale = 1.0 + 0.14 * effFloor + 0.35 * g_spire.loopCount * g_spire.loopCount + 0.12 * g_spire.ascension;
    if (g_spire.relics[RL_ETERNAL_CROWN] > 0) scale *= 1.0 + 0.20 * g_spire.relics[RL_ETERNAL_CROWN];
    double dmgScale = 1.0 + 0.06 * effFloor + 0.20 * g_spire.loopCount + 0.08 * g_spire.ascension;
    if (g_spire.loopAffix == LA_BLOOD_MOON) dmgScale *= 1.25;
    if (g_spire.loopAffix == LA_WITCH_EROSION) dmgScale *= 1.15;

    bool isBoss = (tier == 4 || tier == 5);
    bool isWitchBoss = (tier == 5);

    if (tier == 4) {
        // Vanilla Act Boss cycling: Boss_King, Boss_Smiles, Boss_Priest (resolved safely via AssetIndex)
        static const char* kBossNames[3] = {"Boss_King", "Boss_Smiles", "Boss_Priest"};
        int obj = AssetIndex(kBossNames[(g_spire.act - 1) % 3]);
        id = obj >= 0 ? MakeObj(x, y, obj) : -1;
        Log("AT: SPIRE: spawned vanilla boss %s (obj %d) -> id %d at %.0f,%.0f", kBossNames[(g_spire.act - 1) % 3], obj, id, x, y);
    }

    if (id < 0) {
        // Use GenerateEnemy(x, y, tier, zone, 0) for rich humanoid & biome enemy variety, fallback to Create*
        static GmlScript gen = (GmlScript)FindScript("gml_Script_GenerateEnemy");
        static const char* kCritters[] = {
            "gml_Script_CreateRat", "gml_Script_CreateCrab", "gml_Script_CreateSlimling",
            "gml_Script_CreateWisp", "gml_Script_CreateFireElemental", "gml_Script_CreateSprite", "gml_Script_CreateFairy"
        };
        if (gen && (tier >= 1 || (rand() % 100 < 65))) {
            RValue a[5] = {}, r = {};
            for (int i = 0; i < 5; i++) a[i].kind = VALUE_REAL;
            a[0].real = x; a[1].real = y;
            a[2].real = tier >= 3 ? 3 : (tier >= 1 ? 2 : 1);
            a[3].real = g_spire.biome % 6;
            a[4].real = 0;
            RValue* aa[5] = {&a[0], &a[1], &a[2], &a[3], &a[4]};
            gen(player, player, &r, 5, aa);
            if ((r.kind & 0xFFFFFF) == VALUE_REAL && r.real >= 100000) id = (int)r.real;
            FreeValue(&r);
        }
        if (id < 0) {
            int pick = (tier >= 2) ? (3 + rand() % 4) : (rand() % 5);
            GmlScript mk = (GmlScript)FindScript(kCritters[pick]);
            if (mk) {
                RValue a[2] = {}, r = {};
                a[0].kind = a[1].kind = VALUE_REAL; a[0].real = x; a[1].real = y;
                RValue* aa[2] = {&a[0], &a[1]};
                mk(player, player, &r, 2, aa);
                if ((r.kind & 0xFFFFFF) == VALUE_REAL && r.real >= 100000) id = (int)r.real;
                FreeValue(&r);
            }
        }
    }

    void* inst = id >= 100000 ? WorldInst(id) : nullptr;
    if (!inst) return -1;

    // Ensure hostile team (!= player team)
    double pTeam = player ? WorldReal(player, V_TEAM, 0) : 0;
    if (WorldReal(inst, V_TEAM, 1) == pTeam) SetR(inst, V_TEAM, pTeam == 0 ? 1 : 0);

    double baseHp = WorldReal(inst, V_HEALTHMAX, 20);
    if (baseHp < 8) baseHp = 8;
    double mult = scale;
    if (tier == 3) mult *= 2.4;      // Elite
    if (tier == 4) mult *= 2.0;      // Vanilla Boss already has high base HP
    if (tier == 5) mult *= 6.5;      // Witch Lord Boss
    double targetHp = baseHp * mult;
    if (targetHp < 18 * scale) targetHp = 18 * scale;
    SetR(inst, V_LEVEL, (double)(1 + effFloor / 2));
    SetR(inst, V_HEALTHMAX, targetHp);
    SetR(inst, V_HEALTH, targetHp);
    // Wake & aggro immediately on the player so arena enemies never idle/sleep (Z / ZZ)
    SetR(inst, V_RESTING, 0);
    SetR(inst, V_BRAIN_REST, 0);
    if (player) {
        int pid = InstId(player);
        SetR(inst, V_ATTACK_TARGET, (double)pid);
        SetR(inst, V_CHASE_TARGET, (double)pid);
    }

    // Track every arena enemy (for clear detection, damage scaling, elite affixes & boss phases)
    SpireElite e = {};
    e.instId = id;
    e.affixes = affixes;
    e.timer1 = 60 + rand() % 60;
    e.timer2 = 90 + rand() % 90;
    e.isBoss = isBoss;
    e.isWitchBoss = isWitchBoss;
    e.scaledMaxHp = targetHp;
    e.baseMaxHp = baseHp;
    e.dmgMul = dmgScale * (tier == 3 ? 1.25 : tier == 5 ? 1.45 : 1.0);
    e.lx = x; e.ly = y;
    s_tracked.push_back(e);

    FxRing(x, y, 4, isBoss ? 40 : 22, 18, isWitchBoss ? K_CRIMSON : (affixes ? K_GOLD : K_WHITE), 0);
    FxSparks(x, y - 6, isBoss ? 14 : 6, 2.0f, 16, isWitchBoss ? K_CRIMSON : K_GOLD, 0, 0.04f);
    return id;
}

static void QueueWave(int waveIdx) {
    s_spawns.clear();
    int nt = g_spire.curNodeType;
    bool big = (nt == NT_BIG_COMBAT || nt == NT_BIG_ELITE);
    bool eliteRoom = (nt == NT_ELITE || nt == NT_BIG_ELITE);
    bool bossRoom = (nt == NT_BOSS);
    bool witchBiome = (g_spire.biome == BM_WITCH_LABYRINTH);

    float x0 = (g_spire.tx0 + 2) * 16.f, x1 = (g_spire.tx0 + g_spire.tw - 2) * 16.f;
    float y0 = (g_spire.ty0 + 2) * 16.f, y1 = (g_spire.ty0 + g_spire.th - 4) * 16.f;
    float cx = (g_spire.tx0 + g_spire.tw * 0.5f) * 16.f;
    float cy = (g_spire.ty0 + g_spire.th * 0.42f) * 16.f;

    auto pickSafeSpot = [&](float* ox, float* oy) {
        for (int tries = 0; tries < 24; tries++) {
            float fx = RndF(x0, x1), fy = RndF(y0, y1);
            int lx = (int)(fx / 16.f) - g_spire.tx0, ly = (int)(fy / 16.f) - g_spire.ty0;
            if (TemplateCell(g_spire.templateId, lx, ly, g_spire.tw, g_spire.th) == 1) continue;
            float dx = fx - g_spire.startX, dy = fy - g_spire.startY;
            if (dx * dx + dy * dy < 64.f * 64.f) continue; // never spawn on player's face
            *ox = fx; *oy = fy; return;
        }
        *ox = cx; *oy = cy;
    };

    if (bossRoom) {
        int afCount = g_spire.act >= 3 ? 2 : 1;
        if (g_spire.loopCount > 0) afCount = 3;
        if (witchBiome) {
            // Witch Lord Boss + 3 Witch Familiars
            s_spawns.push_back({cx, cy, 55, 5, PickAffixes(afCount + 1, g_spire.act, true)});
            for (int k = 0; k < 3; k++) {
                float a = k * 2.094f;
                s_spawns.push_back({cx + cosf(a) * 56.f, cy + sinf(a) * 40.f, 48 + k * 8, 1, 0});
            }
        } else {
            s_spawns.push_back({cx, cy, 55, 4, PickAffixes(afCount, g_spire.act, false)});
            int escorts = 2 + (g_spire.act > 2 ? 1 : 0);
            for (int k = 0; k < escorts; k++) {
                float sx, sy; pickSafeSpot(&sx, &sy);
                s_spawns.push_back({sx, sy, 48 + k * 6, 1, 0});
            }
        }
        SfxPlay("spire_boss", 0.9, 1.0, 0.0);
        return;
    }

    int baseCount = big ? (6 + g_spire.act / 2 + waveIdx) : (3 + g_spire.act / 2 + (waveIdx > 0 ? 1 : 0));
    if (baseCount > 11) baseCount = 11;
    int eliteCount = 0;
    if (nt == NT_ELITE && waveIdx == g_spire.waveMax - 1) eliteCount = 1 + (g_spire.loopAffix == LA_TWIN_ELITES ? 1 : 0);
    if (nt == NT_BIG_ELITE) eliteCount = (waveIdx == g_spire.waveMax - 1) ? 2 : 1;
    if (nt == NT_BIG_COMBAT && waveIdx == g_spire.waveMax - 1) eliteCount = 1; // Big combat finale mini-elite

    int afPerElite = g_spire.loopCount > 0 ? 3 : (g_spire.act >= 3 ? 2 : 1);
    for (int i = 0; i < eliteCount; i++) {
        float sx, sy; pickSafeSpot(&sx, &sy);
        s_spawns.push_back({sx, sy, 48 + i * 8, 3, PickAffixes(afPerElite, g_spire.act, witchBiome)});
    }
    for (int i = 0; i < baseCount; i++) {
        float sx, sy; pickSafeSpot(&sx, &sy);
        int t = (i % 3 == 0) ? 1 : 0;
        s_spawns.push_back({sx, sy, 42 + (i % 5) * 6, t, 0});
    }
    if (eliteCount > 0) SfxPlay("spire_elite", 0.85, 1.0, 0.0);
    (void)eliteRoom;
}

void SpireArenaSpawnChest(float x, float y, bool gem) {
    int oChest = AssetIndex("FreeChest");
    int id = oChest >= 0 ? MakeObj(x, y, oChest) : -1;
    if (id >= 100000) s_arenaProps.push_back(id);
    if (gem && oChest >= 0) {
        int id2 = MakeObj(x + 22.f, y, oChest);
        if (id2 >= 100000) s_arenaProps.push_back(id2);
    }
    FxRing(x, y, 4, 26, 20, gem ? K_GOLD : K_CYAN, 0);
}

bool SpireArenaBuild(void* player, int nodeType, int biome, int act, int nodeIdx) {
    if (!player) return false;
    s_tracked.clear();
    s_spawns.clear();
    s_warcryActive = 0;
    s_timeWarpFrames = 0;

    RValue* ww = GlobalSlot(G_WORLD_W);
    RValue* wh = GlobalSlot(G_WORLD_H);
    int W = (ww && (ww->kind & 0xFFFFFF) == VALUE_REAL) ? (int)ww->real : 64;
    int H = (wh && (wh->kind & 0xFFFFFF) == VALUE_REAL) ? (int)wh->real : 64;

    // Choose room size by node type
    int tw = 20, th = 14;
    int tmpl = 0;
    if (nodeType == NT_BIG_COMBAT) { tw = 28; th = 18; tmpl = 10 + (rand() % 2); }
    else if (nodeType == NT_BIG_ELITE) { tw = 30; th = 18; tmpl = 10 + (rand() % 2); }
    else if (nodeType == NT_BOSS) { tw = 26; th = 16; tmpl = 13; }
    else if (nodeType == NT_SHOP || nodeType == NT_FORGE) { tw = 18; th = 12; tmpl = 12; }
    else if (nodeType == NT_CAMPFIRE || nodeType == NT_TREASURE || nodeType == NT_EVENT) { tw = 18; th = 12; tmpl = 0; }
    else {
        tw = 20 + (rand() % 2) * 2; th = 14;
        tmpl = (biome == BM_WITCH_LABYRINTH && (rand() % 2 == 0)) ? 9 : (rand() % 10);
    }
    if (tw > W - 8) tw = W - 8;
    if (th > H - 8) th = H - 8;
    if (tw < 14) tw = 14;
    if (th < 10) th = 10;

    int tx0 = (W - tw) / 2;
    int ty0 = (H - th) / 2;
    if (tx0 < 3) tx0 = 3;
    if (ty0 < 3) ty0 = 3;

    g_spire.tx0 = tx0; g_spire.ty0 = ty0; g_spire.tw = tw; g_spire.th = th;
    g_spire.templateId = tmpl;
    g_spire.curNodeType = nodeType;
    g_spire.startX = (tx0 + tw * 0.5f) * 16.f;
    g_spire.startY = (ty0 + th - 2.5f) * 16.f;
    g_spire.portalX = (tx0 + tw * 0.5f) * 16.f;
    g_spire.portalY = (ty0 + 2.0f) * 16.f;

    void* world = FindWorldObj();
    if (!world) { Log("SPIRE: World instance not found!"); return false; }

    ClearEntireDungeonWorld(player);

    int wallId = 1, pillarId = 2, floorId = 16, accentFloorId = 22;
    BiomeTiles(biome, &wallId, &pillarId, &floorId, &accentFloorId);

    // Clear global flooded/slime floor modifiers so the arena is always dry solid ground
    if (RValue* fl = GlobalSlot(G_FLOOR_FLOODED)) { fl->kind = VALUE_REAL; fl->real = 0; }
    if (RValue* sl = GlobalSlot(G_FLOOR_SLIME))   { sl->kind = VALUE_REAL; sl->real = 0; }

    // Step 1: Wipe the ENTIRE surrounding map (viewport-wide margin) into clean dark solid rock so ZERO vanilla dungeon rooms remain!
    int wipeX0 = tx0 - 30; if (wipeX0 < 1) wipeX0 = 1;
    int wipeY0 = ty0 - 22; if (wipeY0 < 1) wipeY0 = 1;
    int wipeX1 = tx0 + tw + 30; if (wipeX1 > W - 2) wipeX1 = W - 2;
    int wipeY1 = ty0 + th + 22; if (wipeY1 > H - 2) wipeY1 = H - 2;
    for (int ty = wipeY0; ty <= wipeY1; ty++) {
        for (int tx = wipeX0; tx <= wipeX1; tx++) {
            GSetReal(G_WALL_DATA, tx, ty, wallId);
            GSetReal(G_WALL_IDX, tx, ty, 0);
            GSetReal(G_WALL_VIS, tx, ty, 0);
            GSetReal(G_WORLD_DATA, tx, ty, 1.0);
            GSetReal(G_FLOOR_DATA, tx, ty, floorId);
            GSetReal(G_WATER_CACHE, tx, ty, 0);
        }
    }

    int oTrap = AssetIndex("Trap");
    // Step 2: Build the brand-new sealed arena from scratch!
    // Force dirty sentinel (999) in Wall_Data BEFORE ChangeWall so ChangeWall NEVER early-returns and ALWAYS updates
    // Wall_Data, Wall_IndexCache, Wall_Visible, World_Data (+1 / -1), and WorldPath (mp_grid) cleanly!
    for (int dy = -1; dy <= th; dy++) {
        for (int dx = -1; dx <= tw; dx++) {
            int tx = tx0 + dx, ty = ty0 + dy;
            if (tx < 1 || ty < 1 || tx >= W - 1 || ty >= H - 1) continue;
            bool border = (dx <= 0 || dx >= tw - 1 || dy <= 0 || dy >= th - 1);
            GSetReal(G_WALL_DATA, tx, ty, 999);
            if (border) {
                CallChangeWall(world, tx, ty, wallId);
                GSetReal(G_WORLD_DATA, tx, ty, 1.0);
                GSetReal(G_WALL_VIS, tx, ty, 1.0);
                SetFloorTile(tx, ty, floorId);
            } else {
                int cell = TemplateCell(tmpl, dx, dy, tw, th);
                if (cell == 1) {
                    CallChangeWall(world, tx, ty, pillarId);
                    GSetReal(G_WORLD_DATA, tx, ty, 1.0);
                    GSetReal(G_WALL_VIS, tx, ty, 1.0);
                    SetFloorTile(tx, ty, floorId);
                } else {
                    CallChangeWall(world, tx, ty, 0);
                    GSetReal(G_WALL_DATA, tx, ty, 0);
                    GSetReal(G_WORLD_DATA, tx, ty, -1.0);
                    GSetReal(G_WALL_VIS, tx, ty, 1.0);
                    SetFloorTile(tx, ty, cell == 2 ? accentFloorId : floorId);
                    if (cell == 3 && oTrap >= 0) {
                        int tr = MakeObj(tx * 16.f + 8.f, ty * 16.f + 8.f, oTrap);
                        if (tr >= 100000) s_arenaProps.push_back(tr);
                    }
                }
            }
        }
    }
    RefreshFloorSurfaces(world, wipeX0, wipeY0, wipeX1 - wipeX0 + 1, wipeY1 - wipeY0 + 1);

    // Self-check every open interior tile via the game's real gml_Script_CheckIfSolid to prove ZERO invisible walls!
    static GmlScript checkSolid = (GmlScript)FindScript("gml_Script_CheckIfSolid");
    if (checkSolid) {
        int openTotal = 0, blockedCount = 0;
        for (int dy = 1; dy <= th - 2; dy++) {
            for (int dx = 1; dx <= tw - 2; dx++) {
                if (TemplateCell(tmpl, dx, dy, tw, th) == 1) continue;
                openTotal++;
                int tx = tx0 + dx, ty = ty0 + dy;
                RValue a[2] = {}, r = {};
                a[0].kind = a[1].kind = VALUE_REAL;
                a[0].real = tx * 16.0 + 8.0; a[1].real = ty * 16.0 + 8.0;
                RValue* aa[2] = {&a[0], &a[1]};
                checkSolid(player, player, &r, 2, aa);
                bool sol = ((r.kind & 0xFFFFFF) == VALUE_REAL && r.real > 0.5);
                FreeValue(&r);
                if (sol) {
                    blockedCount++;
                    // Emergency repair if anything still marked it solid
                    GSetReal(G_WORLD_DATA, tx, ty, -1.0);
                    GSetReal(G_WALL_DATA, tx, ty, 0);
                }
            }
        }
        Log("SPIRE: CheckIfSolid audit: %d/%d open tiles walkable, %d blocked", openTotal - blockedCount, openTotal, blockedCount);
    }

    // Resolve object indices via AssetIndex (fail-safe)
    int oTorch = AssetIndex("Torch");
    int oPeddler = AssetIndex("Peddler");
    int oAnvil = AssetIndex("Anvil");
    int oWorkbench = AssetIndex("Workbench");

    // Place torches along arena walls for rich native Dredgers lighting
    int torchStep = tw >= 26 ? 6 : 5;
    for (int dx = 2; dx <= tw - 3 && oTorch >= 0; dx += torchStep) {
        int t1 = MakeObj((tx0 + dx) * 16.f + 8.f, (ty0 + 1) * 16.f + 6.f, oTorch);
        int t2 = MakeObj((tx0 + dx) * 16.f + 8.f, (ty0 + th - 2) * 16.f + 10.f, oTorch);
        if (t1 >= 100000) s_arenaProps.push_back(t1);
        if (t2 >= 100000) s_arenaProps.push_back(t2);
    }

    // Move player cleanly to south entrance
    SetPos(player, g_spire.startX, g_spire.startY);
    FxRing(g_spire.startX, g_spire.startY, 4, 34, 24, biome == BM_WITCH_LABYRINTH ? K_CRIMSON : K_CYAN, 0);

    // Non-combat room props
    float midX = (tx0 + tw * 0.5f) * 16.f, midY = (ty0 + th * 0.45f) * 16.f;
    if (nodeType == NT_SHOP && oPeddler >= 0) {
        int ped = MakeObj(midX - 48.f, midY - 12.f, oPeddler);
        if (ped >= 100000) s_arenaProps.push_back(ped);
    } else if (nodeType == NT_FORGE) {
        int anv = oAnvil >= 0 ? MakeObj(midX - 32.f, midY - 8.f, oAnvil) : -1;
        int wb  = oWorkbench >= 0 ? MakeObj(midX + 32.f, midY - 8.f, oWorkbench) : -1;
        if (anv >= 100000) s_arenaProps.push_back(anv);
        if (wb >= 100000) s_arenaProps.push_back(wb);
    } else if (nodeType == NT_TREASURE) {
        SpireArenaSpawnChest(midX, midY, true);
    }

    // Configure waves
    bool isFight = (nodeType == NT_COMBAT || nodeType == NT_BIG_COMBAT || nodeType == NT_ELITE || nodeType == NT_BIG_ELITE || nodeType == NT_BOSS);
    if (isFight) {
        g_spire.waveCur = 0;
        if (nodeType == NT_BOSS) g_spire.waveMax = 1;
        else if (nodeType == NT_BIG_ELITE) g_spire.waveMax = 3 + (act >= 3 ? 1 : 0);
        else if (nodeType == NT_BIG_COMBAT) g_spire.waveMax = 3;
        else if (nodeType == NT_ELITE) g_spire.waveMax = 2;
        else g_spire.waveMax = (act >= 2 || nodeIdx >= 4) ? 2 : 1;
        g_spire.portalOpen = false;
        g_spire.prepTimer = 25;
        g_spire.phase = SP_ARENA_PREP;
        SpireRelicOnRoomStart(player);
        SfxPlay("spire_lock", 0.85, 1.0, 0.0);
    } else {
        g_spire.waveCur = g_spire.waveMax = 0;
        g_spire.portalOpen = true;
        g_spire.phase = SP_ARENA_CLEAR;
        if (nodeType == NT_EVENT) SpireEventOpen();
        else if (nodeType == NT_CAMPFIRE) SpireCampfireOpen();
        else if (nodeType == NT_SHOP) SpireShopOpen();
        else if (nodeType == NT_FORGE) SpireForgeOpen();
        else if (nodeType == NT_TREASURE) SpireRelicOpenDraft(1, 3, 1);
    }
    Log("SPIRE: Arena built node=%d (%s) biome=%d (%s) %dx%d at %d,%d tmpl=%d waves=%d",
        nodeType, SpireNodeName(nodeType), biome, SpireBiomeName(biome), tw, th, tx0, ty0, tmpl, g_spire.waveMax);
    return true;
}

int SpireArenaAliveCount() {
    int alive = (int)s_spawns.size();
    for (auto& e : s_tracked) {
        void* inst = WorldInst(e.instId);
        if (inst && Alive(inst)) alive++;
    }
    return alive;
}

void SpireArenaClearEnemiesForTest() {
    s_spawns.clear();
    void* p = PlayerInst();
    for (auto& e : s_tracked) {
        void* inst = WorldInst(e.instId);
        if (inst && Alive(inst)) {
            if (p) DealDamage(p, inst, 999999.0, 0);
            SetR(inst, V_HEALTH, 0);
            SetPos(inst, 24.f, 24.f);
        }
    }
}

void SpireArenaReset() {
    s_tracked.clear();
    s_spawns.clear();
    s_arenaProps.clear();
    s_warcryActive = 0;
    s_timeWarpFrames = 0;
}

// 16 Elite Affix runtime behaviors + wave progression + clear trigger
void SpireArenaTick(void* player) {
    if (!g_spire.active || !player) return;
    s_tick++;
    if (s_warcryActive > 0) s_warcryActive--;
    if (s_timeWarpFrames > 0) {
        s_timeWarpFrames--;
        if (s_tick % 20 == 0) {
            float dx = PosX(player) - s_timeWarpX, dy = PosY(player) - s_timeWarpY;
            if (dx * dx + dy * dy < 64.f * 64.f) StatusApply(ST_SLOW, player, player, 30, 0.78);
        }
    }

    // Witch Labyrinth ambient visuals
    if (g_spire.biome == BM_WITCH_LABYRINTH && s_tick % 12 == 0) {
        float x = RndF((g_spire.tx0 + 1) * 16.f, (g_spire.tx0 + g_spire.tw - 1) * 16.f);
        float y = RndF((g_spire.ty0 + 1) * 16.f, (g_spire.ty0 + g_spire.th - 1) * 16.f);
        FxPart(PK_SHARD, x, y, RndF(-0.3f, 0.3f), -0.5f, 36, 0.9f, (s_tick % 24 == 0) ? K_CRIMSON : K_PURPLE, 0, 0);
    }
    if (g_spire.biome == BM_WITCH_LABYRINTH && s_tick % 90 == 1) {
        FxCircleAt(FxFamilyOf("witch"), (g_spire.tx0 + g_spire.tw * 0.5f) * 16.f, (g_spire.ty0 + g_spire.th * 0.5f) * 16.f, 2.8f, 92, K_CRIMSON, false, 0);
    }

    // Clamp player inside sealed arena during combat so dashes/blinks can never escape
    float minX = (g_spire.tx0 + 1.3f) * 16.f, maxX = (g_spire.tx0 + g_spire.tw - 1.3f) * 16.f;
    float minY = (g_spire.ty0 + 1.3f) * 16.f, maxY = (g_spire.ty0 + g_spire.th - 1.3f) * 16.f;
    float px = PosX(player), py = PosY(player);
    if (px < minX || px > maxX || py < minY || py > maxY) {
        float nx = px < minX ? minX : (px > maxX ? maxX : px);
        float ny = py < minY ? minY : (py > maxY ? maxY : py);
        SetPos(player, nx, ny);
        px = nx; py = ny;
    }

    // Prep -> Fight
    if (g_spire.phase == SP_ARENA_PREP) {
        if (--g_spire.prepTimer <= 0) {
            g_spire.phase = SP_ARENA_FIGHT;
            QueueWave(0);
        }
        return;
    }

    // Pending wave telegraphs -> spawn
    for (size_t i = 0; i < s_spawns.size();) {
        auto& sp = s_spawns[i];
        if (sp.delay % 12 == 0) {
            FxRing(sp.x, sp.y, 14, 4, 12, sp.tier >= 4 ? K_CRIMSON : (sp.tier == 3 ? K_GOLD : K_CYAN), 0);
        }
        if (--sp.delay <= 0) {
            SpawnOneEnemy(player, sp.x, sp.y, sp.tier, sp.affixes);
            s_spawns.erase(s_spawns.begin() + i);
        } else i++;
    }

    // Tick tracked elites & bosses
    for (size_t i = 0; i < s_tracked.size();) {
        auto& e = s_tracked[i];
        void* inst = WorldInst(e.instId);
        if (!inst || !Alive(inst)) {
            // On-death affixes: Splitter & Vengeance
            if (e.affixes & (1u << AF_SPLITTER)) {
                for (int k = 0; k < 2; k++) {
                    int cid = SpawnOneEnemy(player, e.lx + (k ? 14.f : -14.f), e.ly, 0, 0);
                    if (void* ci = WorldInst(cid)) { SetR(ci, V_HEALTHMAX, e.scaledMaxHp * 0.30); SetR(ci, V_HEALTH, e.scaledMaxHp * 0.30); }
                }
                FxRing(e.lx, e.ly, 4, 28, 16, K_GREEN, 0);
            }
            if (e.affixes & (1u << AF_VENGEANCE)) {
                float ex = e.lx, ey = e.ly;
                FxRing(ex, ey, 6, 48, 55, K_RED, 0);
                FxGlow(ex, ey, 22, 55, K_ORANGE, 0);
                extern void MgLater(int, void*, std::function<void(void*)>);
                double boomDmg = 6.0 * e.dmgMul;
                MgLater(55, player, [ex, ey, boomDmg](void* pl) {
                    FxRing(ex, ey, 6, 52, 16, K_ORANGE, 0);
                    FxSparks(ex, ey, 14, 2.5f, 20, K_RED, 0, 0.04f);
                    float dx = PosX(pl) - ex, dy = PosY(pl) - ey;
                    if (dx * dx + dy * dy <= 52.f * 52.f) DealDamage(pl, pl, boomDmg, 0);
                });
            }
            if (e.affixes & (1u << AF_WITCH_CURSE)) {
                MagicAddCorruptionPct(-10.0);
                if (RValue* c = GlobalSlot(G_COINS)) if ((c->kind & 0xFFFFFF) == VALUE_REAL) c->real += 20;
            }
            s_tracked.erase(s_tracked.begin() + i);
            continue;
        }
        float ex = PosX(inst), ey = PosY(inst);
        e.lx = ex; e.ly = ey;
        if (e.shieldFrames > 0) e.shieldFrames--;

        // Ambient affix aura visualization
        if (e.affixes && s_tick % 18 == 0) {
            for (int af = 0; af < AF_COUNT; af++) {
                if (e.affixes & (1u << af)) {
                    FxRing(ex, ey, 10, 16, 14, AffixColor(af), 0);
                    break;
                }
            }
        }
        if (e.affixes & (1u << AF_WARCRY)) s_warcryActive = 15;
        if (e.affixes & (1u << AF_TIME_WARP)) { s_timeWarpX = ex; s_timeWarpY = ey; s_timeWarpFrames = 15; }

        // Periodic active elite affix abilities
        if (e.affixes) {
            if (--e.timer1 <= 0) {
                e.timer1 = 210; // ~3.5s
                float dx = px - ex, dy = py - ey, dist = sqrtf(dx * dx + dy * dy);
                if (e.affixes & (1u << AF_BULWARK)) {
                    e.shieldFrames = 150;
                    FxRing(ex, ey, 6, 20, 20, K_GOLD, 0);
                }
                if ((e.affixes & (1u << AF_SWIFT)) && dist > 32.f && dist < 180.f) {
                    float nx = ex + dx / dist * 36.f, ny = ey + dy / dist * 36.f;
                    if (nx > minX && nx < maxX && ny > minY && ny < maxY) SetPos(inst, nx, ny);
                    FxBeam(ex, ey - 6, nx, ny - 6, 3.0f, 10, K_CYAN, 0);
                }
                if ((e.affixes & (1u << AF_FROST)) && dist < 72.f) {
                    FxRing(ex, ey, 6, 68, 22, K_ICE, 0);
                    StatusApply(ST_SLOW, player, inst, 90, 0.72);
                }
                if (e.affixes & (1u << AF_THUNDER_ARC)) {
                    float tx = px, ty = py;
                    FxRing(tx, ty, 16, 4, 34, K_BOLT, 0);
                    extern void MgLater(int, void*, std::function<void(void*)>);
                    double bd = 5.0 * e.dmgMul;
                    MgLater(36, player, [tx, ty, bd](void* pl) {
                        FxBeam(tx, ty - 90, tx, ty, 4.0f, 10, K_BOLT, 0);
                        FxSparks(tx, ty, 8, 2.0f, 14, K_WHITE, 0, 0.05f);
                        float ddx = PosX(pl) - tx, ddy = PosY(pl) - ty;
                        if (ddx * ddx + ddy * ddy <= 24.f * 24.f) DealDamage(pl, pl, bd, 0);
                    });
                }
                if (e.affixes & (1u << AF_BULLET_RING)) {
                    FxRing(ex, ey, 4, 24, 16, K_PINK, 0);
                    for (int k = 0; k < 8; k++) {
                        float a = k * 0.7854f + (s_tick * 0.05f);
                        float bx = ex + cosf(a) * 64.f, by = ey + sinf(a) * 64.f;
                        FxBeam(ex, ey - 6, bx, by - 6, 2.5f, 14, K_PINK, 0);
                    }
                    if (dist < 66.f) DealDamage(inst, player, 3.5 * e.dmgMul, 0);
                }
                if ((e.affixes & (1u << AF_PHASE_BLINK)) && dist < 200.f) {
                    float ang = atan2f(py - ey, px - ex) + 3.14159f + RndF(-0.5f, 0.5f);
                    float nx = px + cosf(ang) * 44.f, ny = py + sinf(ang) * 44.f;
                    if (nx > minX && nx < maxX && ny > minY && ny < maxY) {
                        FxSparks(ex, ey - 6, 8, 1.5f, 14, K_CYAN, 0, 0);
                        SetPos(inst, nx, ny);
                        FxRing(nx, ny, 4, 20, 14, K_CYAN, 0);
                    }
                }
            }
            if (--e.timer2 <= 0) {
                e.timer2 = 280;
                float dx = ex - px, dy = ey - py, dist = sqrtf(dx * dx + dy * dy);
                if ((e.affixes & (1u << AF_GRAVITY_WELL)) && dist > 20.f && dist < 130.f) {
                    FxRing(ex, ey, 60, 8, 22, K_INDIGO, 0);
                    SetPos(player, px + dx / dist * 20.f, py + dy / dist * 20.f);
                }
            }
            // Mirage at 50% HP
            if ((e.affixes & (1u << AF_MIRAGE)) && !e.mirageDone) {
                double hp = WorldReal(inst, V_HEALTH, 1), hm = WorldReal(inst, V_HEALTHMAX, 1);
                if (hm > 0 && hp <= hm * 0.5) {
                    e.mirageDone = true;
                    for (int k = 0; k < 2; k++) {
                        int mid = SpawnOneEnemy(player, ex + (k ? 20.f : -20.f), ey, 0, 0);
                        if (void* mi = WorldInst(mid)) { SetR(mi, V_HEALTHMAX, hm * 0.22); SetR(mi, V_HEALTH, hm * 0.22); }
                    }
                    FxRing(ex, ey, 4, 32, 20, K_WHITE, 0);
                }
            }
        }
        // Witch Boss periodic barrage + summon
        if (e.isWitchBoss && s_tick % 180 == 0) {
            FxCircleAt(FxFamilyOf("witch"), ex, ey, 2.0f, 40, K_CRIMSON, false, 0);
            float dx = px - ex, dy = py - ey;
            if (dx * dx + dy * dy < 110.f * 110.f) DealDamage(inst, player, 4.5 * e.dmgMul, 0);
        }
        i++;
    }

    // Check wave / room completion
    if (g_spire.phase == SP_ARENA_FIGHT && s_spawns.empty() && s_tracked.empty()) {
        if (g_spire.waveCur + 1 < g_spire.waveMax) {
            g_spire.waveCur++;
            QueueWave(g_spire.waveCur);
        } else {
            // Room Cleared!
            g_spire.phase = SP_ARENA_CLEAR;
            g_spire.portalOpen = true;
            g_spire.totalCleared++;
            SfxPlay("spire_clear", 0.9, 1.0, 0.0);
            FxRing(g_spire.portalX, g_spire.portalY, 4, 44, 30, K_GOLD, 0);
            SpireRelicOnRoomClear(player);

            // Grant gold + spawn chests + open Relic Draft
            int nt = g_spire.curNodeType;
            int gold = (18 + g_spire.act * 10);
            if (nt == NT_BIG_COMBAT) gold *= 2;
            if (nt == NT_ELITE) gold = (int)(gold * 1.8);
            if (nt == NT_BIG_ELITE) gold *= 3;
            if (nt == NT_BOSS) gold *= 4;
            if (g_spire.relics[RL_DOUBLE_POUCH] > 0) gold = (int)(gold * (1.0 + 0.35 * g_spire.relics[RL_DOUBLE_POUCH]));
            if (g_spire.loopAffix == LA_BLOOD_MOON) gold = (int)(gold * 1.3);
            if (g_spire.loopAffix == LA_GOLD_FEVER) gold = (int)(gold * 1.6);
            if (RValue* c = GlobalSlot(G_COINS)) if ((c->kind & 0xFFFFFF) == VALUE_REAL) c->real += gold;

            // Bonus EXP towards level up
            RValue* xp = InstVar(player, V_EXP);
            if (xp && (xp->kind & 0xFFFFFF) == VALUE_REAL) {
                double addXp = (nt == NT_BIG_COMBAT || nt == NT_ELITE) ? 65.0 : (nt == NT_BIG_ELITE || nt == NT_BOSS) ? 120.0 : 35.0;
                xp->real += addXp * (1.0 + 0.25 * g_spire.act);
            }

            float midX = (g_spire.tx0 + g_spire.tw * 0.5f) * 16.f;
            float midY = (g_spire.ty0 + g_spire.th * 0.48f) * 16.f;
            if (nt == NT_BIG_COMBAT) {
                SpireArenaSpawnChest(midX, midY, true);
                SpireRelicOpenDraft(1, 4, 1); // 4-pick-1 boosted rarity
            } else if (nt == NT_ELITE) {
                SpireArenaSpawnChest(midX, midY, true);
                SpireRelicOpenDraft(2, 3, 1);
            } else if (nt == NT_BIG_ELITE) {
                SpireArenaSpawnChest(midX - 20.f, midY, true);
                SpireArenaSpawnChest(midX + 20.f, midY, true);
                g_spire.freeEnchants++;
                SpireRelicOpenDraft(2, 4, 2); // 2 relic picks + 1 free enchant!
            } else if (nt == NT_BOSS) {
                // Full heal on Act Boss clear + Boss Core Relic draft
                double hm = WorldReal(player, V_HEALTHMAX, 100);
                DealHeal(player, player, hm);
                SpireArenaSpawnChest(midX - 24.f, midY, true);
                SpireArenaSpawnChest(midX + 24.f, midY, true);
                SpireRelicOpenDraft(3, 3, 1);
            } else {
                SpireArenaSpawnChest(midX, midY, false);
                SpireRelicOpenDraft(0, 3, 1);
            }
            Log("SPIRE: Room cleared! node=%d gold=+%d totalCleared=%d", nt, gold, g_spire.totalCleared);
        }
    }
}

double SpireEnemyDamageMul(void* attacker, void* target) {
    if (!g_spire.active) return 1.0;
    double m = 1.0;
    if (attacker) {
        if (SpireElite* e = FindTracked(InstId(attacker))) {
            m *= e->dmgMul;
            if (e->affixes & (1u << AF_BERSERK)) m *= 1.40;
        }
        if (s_warcryActive > 0 && IsEnemy(attacker)) m *= 1.25;
    }
    if (target) {
        if (SpireElite* e = FindTracked(InstId(target))) {
            if (e->affixes & (1u << AF_BULWARK)) m *= (e->shieldFrames > 0 ? 0.45 : 0.70);
        }
    }
    return m;
}

void SpireArenaOnEnemyHit(void* target, void* attacker, double dmg) {
    if (!g_spire.active) return;
    void* p = PlayerInst();
    if (!p) return;
    // Player hit by an elite enemy
    if (target == p && attacker) {
        if (SpireElite* e = FindTracked(InstId(attacker))) {
            if (e->affixes & (1u << AF_VAMPIRIC)) {
                DealHeal(attacker, attacker, dmg * 0.25);
                MagicAddEnergyPct(p, -3.0);
            }
            if (e->affixes & (1u << AF_FROST)) StatusApply(ST_SLOW, p, attacker, 90, 0.75);
            if (e->affixes & (1u << AF_WITCH_CURSE)) {
                StatusApply(ST_CURSE, p, attacker, 180, 1.5);
                MagicAddCorruptionPct(3.0);
            }
        }
    }
    // Elite enemy hit by player -> Thorn Mail retaliation (0.4s icd)
    if (attacker == p && target) {
        if (SpireElite* e = FindTracked(InstId(target))) {
            static unsigned lastThorn;
            if ((e->affixes & (1u << AF_THORN_MAIL)) && GetTickCount() - lastThorn >= 400) {
                lastThorn = GetTickCount();
                FxBeam(PosX(target), PosY(target) - 6, PosX(p), PosY(p) - 6, 2.5f, 8, K_ORANGE, 0);
                DealDamage(target, p, 2.5 * e->dmgMul, 0);
            }
        }
    }
}

void SpireArenaOnEnemyKill(void* player, void* enemy) {
    if (!g_spire.active) return;
    g_spire.totalKills++;
    (void)player; (void)enemy;
}

void SpireArenaDrawWorld() {
    if (!DrawSpriteAvailable()) return;
    static int s_portalSpr = -2, s_warnSpr = -2;
    if (s_portalSpr == -2) {
        s_portalSpr = NanohaSprite("spire_portal_spr");
        s_warnSpr = NanohaSprite("spire_warn_spr");
    }
    if (g_spire.active) {
        // Draw north exit portal: subtle dim seal when locked, vivid glowing portal when cleared & open
        int col = g_spire.portalOpen ? K_GOLD : K_RED;
        int frame = g_spire.portalOpen ? ((s_tick / 8) % 2) : (2 + ((s_tick / 12) % 2));
        if (s_portalSpr >= 0) {
            double sc = g_spire.portalOpen ? 1.15 : 0.75;
            double al = g_spire.portalOpen ? 0.90 : 0.40;
            DrawSpriteExt(nullptr, s_portalSpr, frame, g_spire.portalX, g_spire.portalY, sc, sc, 0, g_spire.portalOpen ? K_WHITE : 0x5555AA, al);
        } else if (s_tick % 16 == 0) {
            FxRing(g_spire.portalX, g_spire.portalY, 4, 18, 16, col, 0);
        }
        // Draw spawn telegraphs
        if (s_warnSpr >= 0) {
            for (auto& sp : s_spawns) {
                DrawSpriteExt(nullptr, s_warnSpr, (s_tick / 6) % 4, sp.x, sp.y, 1.2, 1.2, (s_tick * 4) % 360,
                    sp.tier >= 4 ? K_CRIMSON : (sp.tier == 3 ? K_GOLD : K_CYAN), 0.9);
            }
        }
    } else if (g_spire.riftPlaced) {
        // Floor-1 vanilla Rift Portal
        if (s_portalSpr >= 0) {
            DrawSpriteExt(nullptr, s_portalSpr, (s_tick / 8) % 2, g_spire.riftX, g_spire.riftY, 1.35, 1.35, 0, K_WHITE, 0.95);
        } else if (s_tick % 20 == 0) {
            FxRing(g_spire.riftX, g_spire.riftY, 6, 22, 20, K_PURPLE, 0);
        }
    }
}
