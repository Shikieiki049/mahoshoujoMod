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
void InstanceDestroy(void* inst);
static int MakeObj(double x, double y, int objIndex) { return InstanceCreate(PlayerInst(), x, y, objIndex); }
int AssetIndex(const char* name);
int NanohaSprite(const char* name);
void DrawSpriteExt(void* self, int spr, int sub, double x, double y, double xs, double ys, double rot, int col, double alpha);
bool DrawSpriteAvailable();
void DrawAlpha(double a);
void DrawAlign(int h, int v);
void DrawRect(double x1, double y1, double x2, double y2, int col, bool outline);
void DrawText(double x, double y, const char* s, double scale, int col, double alpha);
void DrawSetFont(int id);
int HudFont(bool cjk);
void GuiVisibleRect(double* x0, double* y0, double* w, double* h);
bool GmlDrawAvailable();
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
    G_CLASS_DATA = 35, G_COINS = 44, G_FLOOR = 65, G_FLOOR_DATA = 66, G_FLOOR_FLOODED = 67, G_FLOOR_SLIME = 68,
    G_JOB_NAME = 80, G_NEXTZONE = 126, G_RACE_AMT = 161, G_WALL_DATA = 199, G_WALL_IDX = 200, G_WALL_VIS = 202,
    G_WATER_CACHE = 207, G_WORLD_DATA = 208, G_WORLD_H = 209, G_WORLD_W = 211,
    V_ATTACK_TARGET = 308, V_BRAIN_REST = 386, V_CHASE_TARGET = 464,
    V_CON = 540, V_DEF = 612, V_DEX = 624, V_ENG = 710, V_EQUIPPED = 718, V_INT = 944, V_INV_SLOT = 951,
    V_SPD = 1446, V_STR = 1528,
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

// Biome -> vanilla WallDataToSprite wall id & 3-layer verified solid DRY Floor_Data palette (from gml_Script_UpdateFloor!)
// NOTE: Floor_Data 1/2/3 are Water/Slime/Lava! Solid walkable floors are 4..23.
static void BiomeTiles(int biome, int* wallId, int* pillarId, int* floorId, int* borderFloorId, int* accentFloorId) {
    switch (biome) {
    case BM_CASTLE:          *wallId = 14; *pillarId = 1;  *floorId = 16; *borderFloorId = 20; *accentFloorId = 22; break; // stone_smooth + stone_edged + carpet
    case BM_CAVERN:          *wallId = 5;  *pillarId = 4;  *floorId = 14; *borderFloorId = 13; *accentFloorId = 19; break; // cavern_smooth + cavern_rough + dirt_edged
    case BM_FORGE:           *wallId = 6;  *pillarId = 7;  *floorId = 21; *borderFloorId = 15; *accentFloorId = 10; break; // forge_edged + stone_rough + metal_plates
    case BM_WATERWORKS:      *wallId = 8;  *pillarId = 9;  *floorId = 23; *borderFloorId = 20; *accentFloorId = 16; break; // waterworks_floor + stone_edged + stone_smooth
    case BM_SEWER:           *wallId = 12; *pillarId = 11; *floorId = 9;  *borderFloorId = 11; *accentFloorId = 18; break; // sewer_tiles + putrid_rough + sewer_pipe
    case BM_LAB:             *wallId = 10; *pillarId = 13; *floorId = 10; *borderFloorId = 20; *accentFloorId = 17; break; // metal_plates + stone_edged + pipe_floor
    case BM_WITCH_LABYRINTH: *wallId = 14; *pillarId = 10; *floorId = 6;  *borderFloorId = 15; *accentFloorId = 22; break; // hemoslate + stone_rough + crimson carpet
    default:                 *wallId = 1;  *pillarId = 2;  *floorId = 16; *borderFloorId = 20; *accentFloorId = 22; break;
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

// Completely wipe & PERMANENTLY DESTROY ALL old vanilla dungeon generators, enemies, chests, merchants,
// furniture, herbs, doors, lights, traps, stairs & loose items across the ENTIRE map!
static void ClearEntireDungeonWorld(void* player) {
    int pid = player ? InstId(player) : -1;
    double pTeam = player ? WorldReal(player, V_TEAM, 0) : 0;
    std::vector<int> toDestroyIds;
    struct ClearCtx { int pid; double pTeam; std::vector<int>* kill; } ctx = {pid, pTeam, &toDestroyIds};
    auto addKill = [](std::vector<int>* v, int id) {
        if (id < 100000) return;
        for (int x : *v) if (x == id) return;
        v->push_back(id);
    };

    // 1. Concrete enemy / character / critter / boss object types
    static const char* kCharObjs[] = {
        "Character", "MeleeCritter", "CasterCritter", "HelpfulCritter", "Critter",
        "Boss", "Boss_King", "Boss_Smiles", "Boss_Priest", "Statue"
    };
    for (const char* oname : kCharObjs) {
        int obj = AssetIndex(oname);
        if (obj < 0) continue;
        ForInstances(obj, [](void* inst, void* c) {
            auto* k = (ClearCtx*)c;
            int id = InstId(inst);
            if (id == k->pid) return;
            double team = WorldReal(inst, V_TEAM, -1);
            if (team == k->pTeam) {
                // Keep allied familiars and bring them cleanly to the arena start
                SetPos(inst, g_spire.startX + RndF(-14, 14), g_spire.startY + RndF(-8, 8));
                return;
            }
            SetPos(inst, 96.f, 96.f);
            SetR(inst, V_HEALTH, 0);
            if (id >= 100000) {
                for (int x : *k->kill) if (x == id) return;
                k->kill->push_back(id);
            }
        }, &ctx);
    }

    // 2. Stop leftover vanilla dungeon generators & destroy ALL old chests, merchants, furniture, herbs, lights, stairs
    static const char* kPropObjs[] = {
        "RoomGen", "FloorGen", "PipeBuilder", "WireBuilder",
        "Furniture", "InvincibleFurniture", "Lever", "Door", "Crate", "Rubble", "WasteCrate",
        "Anvil", "RockStatue", "Pillar", "Chair", "PowerCrystal", "Barrel", "SideTable",
        "WasteBarrel", "FlowerPot", "Shelf", "Rack", "Workbench", "BanquetTable", "Jar",
        "Chest", "FreeChest",
        "HerbParent", "SpringOnion", "Poppers", "Fizshrum", "HotStalks", "Zestpods", "Yesterday", "DryHaze",
        "LightParent", "FlameLight", "Lamp", "LampPlant", "Torch", "EnergyLight", "SoulBurnFlame",
        "MossPatch", "AcidPuddle", "BloodSpikeFloor", "Debris", "FloorSand", "Stardust_Pile",
        "GemWire", "Trap", "MerchantBag", "Coin", "ItemPickUp", "EXPOrb",
        "Stairs", "CastleStairs", "Manhole", "SewerManhole", "StairsDown", "EscapeStairs", "LadderUp",
        "Peddler", "QuoozCrafter", "PeddlersMat", "PeddlerSellSpots", "PeddlerMat", "PeddlerTable", "PeddlerJar"
    };
    for (const char* oname : kPropObjs) {
        int obj = AssetIndex(oname);
        if (obj < 0) continue;
        ForInstances(obj, [](void* inst, void* c) {
            auto* k = (ClearCtx*)c;
            SetPos(inst, 96.f, 96.f);
            int id = InstId(inst);
            if (id >= 100000) {
                for (int x : *k->kill) if (x == id) return;
                k->kill->push_back(id);
            }
        }, &ctx);
    }
    (void)addKill;

    // 3. NEVER destroy OBJ_ITEM (protects player inventory, cash & equipped gear 100%!).
    // Only relocate strictly unowned ground drops (Owner < 0 && Equipped == 0 && not in InventorySlot) out of the arena.
    std::vector<int> keepItems;
    if (player) {
        RValue* inv = InstVar(player, V_INV_SLOT);
        if (inv && (inv->kind & 0xFFFFFF) == VALUE_ARRAY && inv->arr) {
            for (int r = 0; r < inv->arr->numRows; r++) {
                ArrayRow& row = inv->arr->rows[r];
                for (int c = 0; c < row.length; c++) {
                    if ((row.arr[c].kind & 0xFFFFFF) == VALUE_REAL && row.arr[c].real >= 100000)
                        keepItems.push_back((int)row.arr[c].real);
                }
            }
        }
    }
    struct ItemCtx { int pid; std::vector<int>* keep; } ictx = {pid, &keepItems};
    ForInstances(OBJ_ITEM, [](void* inst, void* c) {
        auto* k = (ItemCtx*)c;
        double own = WorldReal(inst, V_OWNER, -4);
        if (own >= 0 || (int)own == k->pid) return;
        if (WorldReal(inst, V_EQUIPPED, 0) > 0) return;
        int iid = InstId(inst);
        for (int ki : *k->keep) if (ki == iid) return;
        SetPos(inst, 96.f, 96.f);
    }, &ictx);

    // Destroy collected instances safely by re-resolving each ID via WorldInst (prevents use-after-free if a parent's Destroy already freed a child like EnergyLight/PeddlerTable)
    for (int id : toDestroyIds) {
        void* live = WorldInst(id);
        if (live) InstanceDestroy(live);
    }
    s_arenaProps.clear();
}

// 18 rich architectural room templates:
// 0=open primary, 1=interior pillar, 2=accent carpet/mosaic, 3=trap,
// 4=architectural chamfered wall (non-rectangular room shapes!),
// 5=destructible barrels/jars/crates in safe side corners, 6=decorative statue/lamp/rack, 7=edged border trim
static int TemplateCell(int tmpl, int lx, int ly, int w, int h) {
    int cx = w / 2, cy = h / 2;
    // Always keep south spawn (cx, h-3) and north portal (cx, 2) completely clear
    if (abs(lx - cx) <= 2 && (ly <= 3 || ly >= h - 4)) return (lx == cx) ? 2 : 0;
    // Perimeter 1-tile stone border trim (unless overridden by template)
    bool edgeTrim = (lx == 1 || lx == w - 2 || ly == 1 || ly == h - 2);
    // Corner Manhattan distance for chamfered octagon / cross rooms
    int cDist = (lx < cx ? lx - 1 : (w - 2 - lx)) + (ly < cy ? ly - 1 : (h - 2 - ly));

    switch (tmpl % 18) {
    case 0: // Octagonal colosseum with corner barrels
        if (cDist <= 1) return 4;
        if (cDist == 2 && (lx == 2 || lx == w - 3)) return 5;
        if (abs(lx - cx) <= 3 && abs(ly - cy) <= 2) return 2;
        return edgeTrim ? 7 : 0;
    case 1: // 4-Pillar cathedral sanctum + side statues
        if ((lx == 4 || lx == w - 5) && (ly == 4 || ly == h - 5)) return 1;
        if ((lx == 2 || lx == w - 3) && ly == cy) return 6;
        if ((lx == 1 || lx == w - 2) && (ly == 1 || ly == h - 2)) return 5;
        if (abs(lx - cx) <= 2 && abs(ly - cy) <= 1) return 2;
        return edgeTrim ? 7 : 0;
    case 2: // Cross carpet hall with recessed corner alcoves
        if (cDist <= 2 && (lx <= 2 || lx >= w - 3) && (ly <= 2 || ly >= h - 3)) return 4;
        if ((lx == cx - 4 || lx == cx + 4) && (ly == cy - 2 || ly == cy + 2)) return 1;
        if (lx == cx || ly == cy) return 2;
        if ((lx == 3 || lx == w - 4) && (ly == 1 || ly == h - 2)) return 5;
        return edgeTrim ? 7 : 0;
    case 3: // Hollow ring gallery + destructible supply corners
        if (abs(lx - cx) == 4 && abs(ly - cy) <= 2 && ly != cy) return 1;
        if (abs(ly - cy) == 3 && abs(lx - cx) <= 3 && lx != cx) return 1;
        if ((lx == 1 || lx == w - 2) && (ly == 2 || ly == h - 3)) return 5;
        if (abs(lx - cx) <= 2 && abs(ly - cy) <= 1) return 2;
        return edgeTrim ? 7 : 0;
    case 4: // Chamfered twin-bridge hall
        if (cDist <= 1) return 4;
        if (ly == cy && (abs(lx - cx) == 2 || abs(lx - cx) == 6)) return 1;
        if (abs(lx - cx) <= 2) return 2;
        if ((lx == 2 || lx == w - 3) && (ly == cy - 2 || ly == cy + 2)) return 5;
        return edgeTrim ? 7 : 0;
    case 5: // Grand altar hall with corner statues & barrels
        if ((lx == 3 || lx == w - 4) && (ly == 3 || ly == h - 4)) return 1;
        if ((lx == 1 || lx == w - 2) && (ly == 1 || ly == h - 2)) return 5;
        if ((lx == 2 || lx == w - 3) && ly == cy) return 6;
        if (abs(lx - cx) <= 3 && abs(ly - cy) <= 2) return 2;
        return edgeTrim ? 7 : 0;
    case 6: // Staggered colonnade + side barrels
        if (lx >= 4 && lx <= w - 5 && ly >= 4 && ly <= h - 5 && (lx % 4 == 0) && (ly % 3 == 1)) return 1;
        if ((lx == 1 || lx == w - 2) && (ly == cy - 1 || ly == cy + 1)) return 5;
        if (lx == cx) return 2;
        return edgeTrim ? 7 : 0;
    case 7: // Spike & trap gauntlet (chamfered)
        if (cDist <= 1) return 4;
        if ((lx == 5 || lx == w - 6) && (ly == 4 || ly == h - 5)) return 3;
        if ((lx == 2 || lx == w - 3) && ly == cy) return 5;
        if (abs(lx - cx) <= 2 && abs(ly - cy) <= 1) return 2;
        return edgeTrim ? 7 : 0;
    case 8: // Side-bunker arena with wall niches
        if ((lx == 5 || lx == w - 6) && abs(ly - cy) <= 2 && ly != cy) return 1;
        if ((lx == 1 || lx == w - 2) && (ly == 1 || ly == h - 2)) return 6;
        if ((lx == 2 || lx == w - 3) && (ly == 2 || ly == h - 3)) return 5;
        if (abs(lx - cx) <= 2) return 2;
        return edgeTrim ? 7 : 0;
    case 9: // Witch octagon sanctum
        if (cDist <= 2) return 4;
        if (abs(lx - cx) == 5 && abs(ly - cy) == 2) return 1;
        if ((lx - cx) * (lx - cx) + (ly - cy) * (ly - cy) <= 16) return 2;
        return edgeTrim ? 7 : 0;
    case 10: // Big team-fight colosseum (28x18+, chamfered corners + side supply crates)
        if (cDist <= 2) return 4;
        if ((lx == 6 || lx == w - 7 || lx == cx) && (ly == 5 || ly == h - 6)) return 1;
        if ((lx == 10 || lx == w - 11) && ly == cy) return 1;
        if ((lx == 2 || lx == w - 3) && (ly == cy - 2 || ly == cy + 2)) return 5;
        if (abs(lx - cx) <= 4 && abs(ly - cy) <= 2) return 2;
        return edgeTrim ? 7 : 0;
    case 11: // Big twin-altar cathedral (30x18+)
        if (cDist <= 1) return 4;
        if ((abs(lx - cx) == 7) && abs(ly - cy) <= 2 && ly != cy) return 1;
        if ((abs(lx - cx) == 3) && (ly == 4 || ly == h - 5)) return 1;
        if ((lx == 2 || lx == w - 3) && (ly == 2 || ly == h - 3)) return 5;
        if ((lx == 2 || lx == w - 3) && ly == cy) return 6;
        if (ly == cy || abs(lx - cx) == 7) return 2;
        return edgeTrim ? 7 : 0;
    case 12: // Cozy Merchant / Forge / Campfire / Event / Treasure hall (chamfered + carpet + decorative edges)
        if (cDist <= 1) return 4;
        if ((lx == 2 || lx == w - 3) && (ly == 2 || ly == h - 3)) return 5;
        if ((lx == 1 || lx == w - 2) && ly == cy) return 6;
        if (abs(lx - cx) <= 5 && abs(ly - cy) <= 2) return 2;
        return edgeTrim ? 7 : 0;
    case 13: // Boss grand throne cathedral
        if (cDist <= 2) return 4;
        if ((lx == 5 || lx == w - 6) && (ly == 4 || ly == h - 5 || ly == cy)) return 1;
        if ((lx == 2 || lx == w - 3) && (ly == cy - 2 || ly == cy + 2)) return 6;
        if (abs(lx - cx) <= 3 && ly >= 3 && ly <= h - 4) return 2;
        return edgeTrim ? 7 : 0;
    case 14: // Asymmetric ruins (diagonal cover + barrel caches)
        if ((lx == cx - 4 && ly == cy - 2) || (lx == cx + 4 && ly == cy + 2) || (lx == cx + 3 && ly == cy - 3) || (lx == cx - 3 && ly == cy + 3)) return 1;
        if ((lx == 1 || lx == w - 2) && (ly == 2 || ly == h - 3)) return 5;
        if (abs(lx - cx) + abs(ly - cy) <= 4) return 2;
        return edgeTrim ? 7 : 0;
    case 15: // Cross-shaped dungeon chapel (deep corner cut-outs!)
        if ((lx <= 3 || lx >= w - 4) && (ly <= 2 || ly >= h - 3)) return 4;
        if ((lx == 4 || lx == w - 5) && ly == cy) return 6;
        if (abs(lx - cx) <= 2 || abs(ly - cy) <= 1) return 2;
        return edgeTrim ? 7 : 0;
    case 16: // Diamond sanctum with 4 supply crates
        if (cDist <= 2) return 4;
        if ((lx == cx - 3 || lx == cx + 3) && (ly == cy - 2 || ly == cy + 2)) return 5;
        if (abs(lx - cx) + abs(ly - cy) <= 5) return 2;
        return edgeTrim ? 7 : 0;
    case 17: // Double-wing barracks
        if ((lx == cx - 5 || lx == cx + 5) && (ly == 3 || ly == h - 4)) return 1;
        if ((lx == 1 || lx == w - 2) && (ly == 1 || ly == h - 2)) return 5;
        if (ly == cy || lx == cx) return 2;
        return edgeTrim ? 7 : 0;
    }
    return edgeTrim ? 7 : 0;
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

// Dynamic vanilla AI Job roster (scanned once from global.JobName [80] — the exact valid indices for SpawnCharacter's AIClass!)
struct VanillaRoster {
    bool ready;
    int maxRace;
    int maxJobs;
    std::vector<int> validJobs;
    std::vector<int> validRaces;
};
static VanillaRoster s_roster;

static bool IsValidRaceId(int r) {
    for (int v : s_roster.validRaces) if (v == r) return true;
    return false;
}

static void EnsureRoster() {
    if (s_roster.ready) return;
    s_roster.ready = true;
    RValue* ra = GlobalSlot(G_RACE_AMT);
    int mr = (ra && (ra->kind & 0xFFFFFF) == VALUE_REAL && ra->real >= 6) ? (int)ra->real : 35;
    if (mr > 36) mr = 36;
    s_roster.maxRace = mr;

    // Validate real 1-based vanilla races from Class_Data (slot 0 & slot 33 are uninitialised / crash SpawnCharacter!)
    for (int r = 1; r <= mr; r++) {
        if (r == 33) continue;
        const char* nm = GGetStr(35, 0, r);
        double setupFn = GGetReal(35, 5, r);
        if (nm && *nm && !strstr(nm, "Uninitialised") && !strstr(nm, "Placeholder") && setupFn > 0) {
            s_roster.validRaces.push_back(r);
        }
    }
    if (s_roster.validRaces.empty()) {
        for (int r = 1; r <= 32; r++) s_roster.validRaces.push_back(r);
    }

    // Inspect global.JobName (80) to discover exact valid AIClass indices (0..N-1)
    RValue* jn = GlobalSlot(G_JOB_NAME);
    int jc = 0;
    if (jn && (jn->kind & 0xFFFFFF) == VALUE_ARRAY && jn->arr && jn->arr->numRows > 0) {
        jc = jn->arr->rows[0].length;
        char buf[512] = ""; int m = 0;
        for (int i = 0; i < jc && i < 32; i++) {
            const char* nm = GGetStr(G_JOB_NAME, 0, i);
            if (nm && *nm && strcmp(nm, "UninitialisedStringID") != 0) {
                s_roster.validJobs.push_back(i);
                m += snprintf(buf + m, sizeof buf - m, " %d=%s", i, nm);
            }
        }
        Log("SPIRE: Roster ready: validRaces=%u (max=%d) validJobs=%u:%s",
            (unsigned)s_roster.validRaces.size(), s_roster.maxRace, (unsigned)s_roster.validJobs.size(), buf);
    }
    if (s_roster.validJobs.empty()) {
        for (int i = 0; i < 4; i++) s_roster.validJobs.push_back(i);
        Log("SPIRE: Roster fallback: validRaces=%u jobs=0..3", (unsigned)s_roster.validRaces.size());
    }
    s_roster.maxJobs = (int)s_roster.validJobs.size();
}

struct BossArchetypeDef {
    const char* title;
    int raceA, raceB;
    int jobPref; // preferred AIClass index (mod validJobs.size())
    int color;
};
// Verified 1-based races & JobName indices (0=战士 1=弓箭手 2=学者 3=焚炎者 4=织血者 5=牧师 6=执法者 8=术士 9=预兆骑士 10=坦克 11=小偷 12=吟游诗人 14=死灵法师)
static const BossArchetypeDef kBossTypes[8] = {
    {"猩红骑士王",   5, 1,  9,  K_CRIMSON}, // BloodFallen / Human 预兆骑士
    {"烈阳大祭司",   11, 2, 5,  K_GOLD},    // Celestial / Elf 牧师
    {"熔炉巨像王",   4, 12, 3,  K_ORANGE},  // Golem / Magnite 焚炎者
    {"冥渊死灵主",   6, 35, 14, K_PURPLE},  // Skulltist / Corpse 死灵法师
    {"时穹魔导使",   14, 13,8,  K_CYAN},    // Quooz / Cyber 术士
    {"深海潮汐领主", 21, 20,1,  K_ICE},     // Crabman / Scilit 弓箭手
    {"腐化粘液女皇", 28, 31,4,  K_GREEN},   // SlimeGirl / Gloomp 织血者
    {"结界大魔女",   11, 5, 8,  K_PINK},    // Witch Labyrinth exclusive: 术士
};

static int PickValidJob(int pref, bool eliteOrBoss) {
    if (s_roster.validJobs.empty()) return 0;
    if (pref >= 0) {
        for (int j : s_roster.validJobs) if (j == pref) return j;
    }
    for (int tries = 0; tries < 16; tries++) {
        int j = s_roster.validJobs[rand() % s_roster.validJobs.size()];
        if (j == 13 || j == 7) continue; // skip Leader (13, expects vanilla squad/room) & Beggar (7, passive non-combatant)
        return j;
    }
    return s_roster.validJobs[0];
}

static int SanitizeRace(int cand) {
    if (IsValidRaceId(cand)) return cand;
    return s_roster.validRaces.empty() ? 1 : s_roster.validRaces[rand() % s_roster.validRaces.size()];
}

static void PickBiomeEnemySpec(int biome, int tier, int* outRace, int* outJob, int* outBossArch) {
    EnsureRoster();
    if (tier == 4 || tier == 5) {
        int arch = (tier == 5 || biome == BM_WITCH_LABYRINTH) ? 7 : ((g_spire.act - 1 + biome) % 7);
        *outBossArch = arch;
        const BossArchetypeDef& bd = kBossTypes[arch];
        *outRace = SanitizeRace((rand() % 2 == 0) ? bd.raceA : bd.raceB);
        *outJob = PickValidJob(bd.jobPref, true);
        return;
    }
    *outBossArch = -1;
    // Verified 1-based races (never 0 or 33!)
    static const int kCastleR[] = {1, 2, 3, 5, 11, 16};
    static const int kCavernR[] = {3, 7, 8, 9, 10, 15, 19};
    static const int kForgeR[]  = {2, 4, 12, 16, 17, 18};
    static const int kWaterR[]  = {20, 21, 22, 23, 24, 25, 26};
    static const int kSewerR[]  = {27, 28, 29, 30, 31, 32};
    static const int kLabR[]    = {4, 13, 14, 17, 18, 24};
    static const int kWitchR[]  = {5, 6, 11, 13, 28, 31, 35};
    const int* rp = kCastleR; int rn = 6;
    switch (biome) {
    case BM_CAVERN:          rp = kCavernR; rn = 7; break;
    case BM_FORGE:           rp = kForgeR;  rn = 6; break;
    case BM_WATERWORKS:      rp = kWaterR;  rn = 7; break;
    case BM_SEWER:           rp = kSewerR;  rn = 6; break;
    case BM_LAB:             rp = kLabR;    rn = 6; break;
    case BM_WITCH_LABYRINTH: rp = kWitchR;  rn = 7; break;
    default: break;
    }
    *outRace = SanitizeRace(rp[rand() % rn]);
    // Pick varied vanilla AI jobs across all verified combat JobName slots
    *outJob = PickValidJob(-1, tier >= 3);
}

static int UnifiedEnemyTeam(void* player) {
    double pTeam = player ? WorldReal(player, V_TEAM, 0) : 0;
    return ((int)pTeam == 1) ? 2 : 1;
}

static int SpawnOneEnemy(void* player, float x, float y, int tier, uint32_t affixes) {
    int id = -1;
    int enemyTeam = UnifiedEnemyTeam(player);
    int playerLv = player ? (int)WorldReal(player, V_LEVEL, 1) : 1;
    double playerSpd = player ? WorldReal(player, V_SPD, 4) : 4;
    if (playerLv < 1) playerLv = 1;

    // Effective progression depth & power scaling (tracks BOTH Spire Act/Floor AND player level so fights stay engaging!)
    int effFloor = (g_spire.act - 1) * 8 + g_spire.totalCleared + 1;
    int targetLv = 1 + (g_spire.act - 1) * 3 + g_spire.totalCleared / 2;
    if (targetLv < playerLv - 1 + g_spire.act) targetLv = playerLv - 1 + g_spire.act;
    if (tier == 3) targetLv += 2;
    if (tier >= 4) targetLv += 4;
    if (targetLv > 60) targetLv = 60;

    double scale = 1.0 + 0.22 * effFloor + 0.45 * g_spire.loopCount * g_spire.loopCount + 0.16 * g_spire.ascension;
    if (g_spire.relics[RL_ETERNAL_CROWN] > 0) scale *= 1.0 + 0.20 * g_spire.relics[RL_ETERNAL_CROWN];
    double dmgScale = 1.15 + 0.10 * effFloor + 0.25 * g_spire.loopCount + 0.10 * g_spire.ascension;
    if (g_spire.loopAffix == LA_BLOOD_MOON) dmgScale *= 1.25;
    if (g_spire.loopAffix == LA_WITCH_EROSION) dmgScale *= 1.15;

    bool isBoss = (tier == 4 || tier == 5);
    bool isWitchBoss = (tier == 5);
    int raceId = 0, clsId = 0, bossArch = -1;
    PickBiomeEnemySpec(g_spire.biome, tier, &raceId, &clsId, &bossArch);

    // 1. Prefer vanilla SpawnCharacter(x, y, race, aiClass, level, extraLv, team, 0) for rich multi-race/class enemies & ALL 8 Bosses!
    static GmlScript spawnChar = (GmlScript)FindScript("gml_Script_SpawnCharacter");
    static GmlScript genEnemy = (GmlScript)FindScript("gml_Script_GenerateEnemy");
    static const char* kBiomeCritters[BM_COUNT][3] = {
        {"gml_Script_CreateRat", "gml_Script_CreateSlimling", "gml_Script_CreateWisp"},
        {"gml_Script_CreateCrab", "gml_Script_CreateRat", "gml_Script_CreateWisp"},
        {"gml_Script_CreateFireElemental", "gml_Script_CreateFireElemental", "gml_Script_CreateWisp"},
        {"gml_Script_CreateCrab", "gml_Script_CreateSprite", "gml_Script_CreateFairy"},
        {"gml_Script_CreateSlimling", "gml_Script_CreateRat", "gml_Script_CreateWisp"},
        {"gml_Script_CreateWisp", "gml_Script_CreateFairy", "gml_Script_CreateFireElemental"},
        {"gml_Script_CreateFairy", "gml_Script_CreateWisp", "gml_Script_CreateSprite"},
    };

    bool wantCritter = (!isBoss && tier == 0 && (rand() % 100 < 24));
    int critIdx = rand() % 3;
    int bIdx = (g_spire.biome >= 0 && g_spire.biome < BM_COUNT) ? g_spire.biome : 0;
    if (!wantCritter && spawnChar) {
        RValue a[8] = {}, r = {};
        for (int i = 0; i < 8; i++) a[i].kind = VALUE_REAL;
        a[0].real = x; a[1].real = y;
        a[2].real = raceId;
        a[3].real = clsId;
        a[4].real = targetLv > 20 ? 20 : targetLv;
        a[5].real = isBoss ? 2 : (tier == 3 ? 1 : 0);
        a[6].real = enemyTeam;
        a[7].real = 0;
        RValue* aa[8] = {&a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7]};
        spawnChar(player, player, &r, 8, aa);
        if ((r.kind & 0xFFFFFF) == VALUE_REAL && r.real >= 100000) id = (int)r.real;
        FreeValue(&r);
    }
    if (id < 0 && !wantCritter && genEnemy) {
        RValue a[6] = {}, r = {};
        for (int i = 0; i < 6; i++) a[i].kind = VALUE_REAL;
        a[0].real = x; a[1].real = y;
        a[2].real = tier >= 3 ? 3 : (tier >= 1 ? 2 : 1);
        a[3].real = g_spire.biome % 6;
        a[4].real = 0; a[5].real = 0;
        RValue* aa[6] = {&a[0], &a[1], &a[2], &a[3], &a[4], &a[5]};
        genEnemy(player, player, &r, 6, aa);
        if ((r.kind & 0xFFFFFF) == VALUE_REAL && r.real >= 100000) id = (int)r.real;
        FreeValue(&r);
    }
    if (id < 0) {
        GmlScript mk = (GmlScript)FindScript(kBiomeCritters[bIdx][critIdx]);
        if (mk) {
            // CreateRat reads up to 4 args ([esi+0xc]); pass 4 zero-padded args for all Create* critter scripts!
            RValue a[4] = {}, r = {};
            for (int i = 0; i < 4; i++) a[i].kind = VALUE_REAL;
            a[0].real = x; a[1].real = y; a[2].real = 0; a[3].real = 0;
            RValue* aa[4] = {&a[0], &a[1], &a[2], &a[3]};
            mk(player, player, &r, 4, aa);
            if ((r.kind & 0xFFFFFF) == VALUE_REAL && r.real >= 100000) id = (int)r.real;
            FreeValue(&r);
        }
    }

    void* inst = id >= 100000 ? WorldInst(id) : nullptr;
    if (!inst) return -1;

    // 2. UNIFIED HOSTILE TEAM so arena enemies NEVER fight each other!
    SetR(inst, V_TEAM, (double)enemyTeam);

    // 3. REAL FULL-STAT & HP SCALING so enemies hit hard, move fast enough to land hits, and match player power!
    double baseHp = WorldReal(inst, V_HEALTHMAX, 24);
    if (baseHp < 16) baseHp = 16;
    double mult = scale;
    if (tier == 3) mult *= 2.6;
    if (isBoss)    mult *= (isWitchBoss ? 6.8 : 5.8);
    double targetHp = baseHp * mult;
    double floorMinHp = (26.0 + effFloor * 9.0 + playerLv * 7.0) * (isBoss ? 5.2 : (tier == 3 ? 2.4 : 1.0));
    if (targetHp < floorMinHp) targetHp = floorMinHp;
    SetR(inst, V_LEVEL, (double)targetLv);
    SetR(inst, V_HEALTHMAX, targetHp);
    SetR(inst, V_HEALTH, targetHp);

    double statBase = 4.0 + effFloor * 1.15 + playerLv * 0.75 + g_spire.loopCount * 6.0;
    double statMul = isBoss ? 1.70 : (tier == 3 ? 1.35 : 1.0);
    auto raiseStat = [&](int slot, double want) {
        double cur = WorldReal(inst, slot, 1.0);
        if (cur < want) SetR(inst, slot, want);
    };
    raiseStat(V_STR, statBase * statMul);
    raiseStat(V_DEX, statBase * statMul);
    raiseStat(V_INT, statBase * statMul);
    raiseStat(V_ENG, statBase * statMul);
    raiseStat(V_DEF, (2.0 + effFloor * 0.45 + playerLv * 0.35) * statMul);
    double wantSpd = 4.0 + g_spire.act * 1.1 + g_spire.loopCount * 1.5;
    if (wantSpd < playerSpd * 0.62) wantSpd = playerSpd * 0.62;
    if (tier == 3) wantSpd += 1.5;
    if (isBoss)    wantSpd += 2.5;
    if (wantSpd > (isBoss ? 22.0 : 17.0)) wantSpd = isBoss ? 22.0 : 17.0;
    raiseStat(V_SPD, wantSpd);

    // 4. Wake & aggro immediately on the player so arena enemies never idle/sleep (Z / ZZ)
    SetR(inst, V_RESTING, 0);
    SetR(inst, V_BRAIN_REST, 0);
    if (player) {
        int pid = InstId(player);
        SetR(inst, V_ATTACK_TARGET, (double)pid);
        SetR(inst, V_CHASE_TARGET, (double)pid);
    }

    SpireElite e = {};
    e.instId = id;
    e.affixes = affixes;
    e.timer1 = 55 + rand() % 55;
    e.timer2 = 90 + rand() % 80;
    e.isBoss = isBoss;
    e.isWitchBoss = isWitchBoss;
    e.bossArchetype = bossArch;
    e.phase2Done = false;
    e.scaledMaxHp = targetHp;
    e.baseMaxHp = baseHp;
    e.dmgMul = dmgScale * (isBoss ? 1.45 : (tier == 3 ? 1.25 : 1.0));
    e.lx = x; e.ly = y;
    s_tracked.push_back(e);

    int fxCol = (bossArch >= 0) ? kBossTypes[bossArch].color : (affixes ? K_GOLD : K_WHITE);
    FxRing(x, y, 4, isBoss ? 44 : 22, 20, fxCol, 0);
    FxSparks(x, y - 6, isBoss ? 16 : 6, 2.2f, 18, fxCol, 0, 0.04f);
    if (isBoss) {
        Log("SPIRE: Spawned Boss [%s] arch=%d race=%d cls=%d lv=%d hp=%.0f spd=%.1f team=%d id=%d",
            bossArch >= 0 ? kBossTypes[bossArch].title : "Boss", bossArch, raceId, clsId, targetLv, targetHp, wantSpd, enemyTeam, id);
    }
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
            int tc = TemplateCell(g_spire.templateId, lx, ly, g_spire.tw, g_spire.th);
            if (tc == 1 || tc == 4 || tc == 5 || tc == 6) continue;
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
    else if (nodeType == NT_SHOP || nodeType == NT_FORGE) { tw = 22; th = 14; tmpl = 12; }
    else if (nodeType == NT_CAMPFIRE || nodeType == NT_TREASURE || nodeType == NT_EVENT) { tw = 20; th = 14; tmpl = 12; }
    else {
        tw = 20 + (rand() % 2) * 2; th = 14;
        static const int kCombatTmpls[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 14, 15, 16, 17};
        tmpl = (biome == BM_WITCH_LABYRINTH && (rand() % 3 == 0)) ? 9 : kCombatTmpls[rand() % 14];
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

    // Sync vanilla global.Floor to Spire progression so SpawnCharacter, GenerateEnemy, FreeChest & Peddler scale natively!
    int spireFloor = 1 + (act - 1) * 3 + (nodeIdx / 4) + g_spire.loopCount * 5 + g_spire.ascension / 2;
    if (spireFloor < 1) spireFloor = 1;
    if (spireFloor > 25) spireFloor = 25;
    if (RValue* flv = GlobalSlot(G_FLOOR)) { flv->kind = VALUE_REAL; flv->real = (double)spireFloor; }

    SpireStationsClear();
    ClearEntireDungeonWorld(player);

    int wallId = 1, pillarId = 2, floorId = 16, borderFloorId = 20, accentFloorId = 22;
    BiomeTiles(biome, &wallId, &pillarId, &floorId, &borderFloorId, &accentFloorId);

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
    int oBarrel = AssetIndex("Barrel");
    int oCrate = AssetIndex("Crate");
    int oJar = AssetIndex("Jar");
    int oStatue = AssetIndex("RockStatue");
    int oLamp = AssetIndex("Lamp");
    int oPot = AssetIndex("FlowerPot");
    int oCrystal = AssetIndex("PowerCrystal");
    int oFlame = AssetIndex("FlameLight");

    // Step 2: Build the brand-new sealed architectural arena from scratch!
    for (int dy = -1; dy <= th; dy++) {
        for (int dx = -1; dx <= tw; dx++) {
            int tx = tx0 + dx, ty = ty0 + dy;
            if (tx < 1 || ty < 1 || tx >= W - 1 || ty >= H - 1) continue;
            bool border = (dx <= 0 || dx >= tw - 1 || dy <= 0 || dy >= th - 1);
            int cell = border ? 4 : TemplateCell(tmpl, dx, dy, tw, th);
            GSetReal(G_WALL_DATA, tx, ty, 999);
            if (border || cell == 4) {
                CallChangeWall(world, tx, ty, wallId);
                GSetReal(G_WORLD_DATA, tx, ty, 1.0);
                GSetReal(G_WALL_VIS, tx, ty, 1.0);
                SetFloorTile(tx, ty, borderFloorId);
            } else if (cell == 1) {
                CallChangeWall(world, tx, ty, pillarId);
                GSetReal(G_WORLD_DATA, tx, ty, 1.0);
                GSetReal(G_WALL_VIS, tx, ty, 1.0);
                SetFloorTile(tx, ty, borderFloorId);
            } else {
                CallChangeWall(world, tx, ty, 0);
                GSetReal(G_WALL_DATA, tx, ty, 0);
                GSetReal(G_WORLD_DATA, tx, ty, -1.0);
                GSetReal(G_WALL_VIS, tx, ty, 1.0);
                int fTile = (cell == 2) ? accentFloorId : (cell == 7 ? borderFloorId : floorId);
                SetFloorTile(tx, ty, fTile);
                if (cell == 3 && oTrap >= 0) {
                    int tr = MakeObj(tx * 16.f + 8.f, ty * 16.f + 8.f, oTrap);
                    if (tr >= 100000) s_arenaProps.push_back(tr);
                } else if (cell == 5) {
                    // Destructible native supply barrels / crates / jars in safe corners
                    int pick = (dx + dy) % 3;
                    int obj = (pick == 0 && oBarrel >= 0) ? oBarrel : (pick == 1 && oJar >= 0) ? oJar : oCrate;
                    if (obj >= 0) { int pr = MakeObj(tx * 16.f + 8.f, ty * 16.f + 8.f, obj); if (pr >= 100000) s_arenaProps.push_back(pr); }
                } else if (cell == 6) {
                    // Decorative native statues / lamps / flowerpots (keep PowerCrystal strictly in Brass Power Lab!)
                    int obj = (biome == BM_LAB) ? (oCrystal >= 0 ? oCrystal : oLamp) :
                              (biome == BM_WITCH_LABYRINTH) ? (oStatue >= 0 ? oStatue : oLamp) :
                              ((dx % 2 == 0 && oStatue >= 0) ? oStatue : (oPot >= 0 ? oPot : oLamp));
                    if (obj >= 0) { int pr = MakeObj(tx * 16.f + 8.f, ty * 16.f + 8.f, obj); if (pr >= 100000) s_arenaProps.push_back(pr); }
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
                int tc = TemplateCell(tmpl, dx, dy, tw, th);
                if (tc == 1 || tc == 4 || tc == 5 || tc == 6) continue;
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
    int oPedTable = AssetIndex("PeddlerTable");
    int oAnvil = AssetIndex("Anvil");
    int oWorkbench = AssetIndex("Workbench");

    // Place torches along interior wall edges (skip chamfered walls!)
    int torchStep = tw >= 26 ? 6 : 5;
    for (int dx = 3; dx <= tw - 4 && oTorch >= 0; dx += torchStep) {
        if (TemplateCell(tmpl, dx, 1, tw, th) != 4) {
            int t1 = MakeObj((tx0 + dx) * 16.f + 8.f, (ty0 + 1) * 16.f + 6.f, oTorch);
            if (t1 >= 100000) s_arenaProps.push_back(t1);
        }
        if (TemplateCell(tmpl, dx, th - 2, tw, th) != 4) {
            int t2 = MakeObj((tx0 + dx) * 16.f + 8.f, (ty0 + th - 2) * 16.f + 10.f, oTorch);
            if (t2 >= 100000) s_arenaProps.push_back(t2);
        }
    }

    // Move player cleanly to south entrance
    SetPos(player, g_spire.startX, g_spire.startY);
    FxRing(g_spire.startX, g_spire.startY, 4, 34, 24, biome == BM_WITCH_LABYRINTH ? K_CRIMSON : K_CYAN, 0);

    // Physical room furnishings + IN-WORLD interactive stations (ZERO forced modal GUIs!)
    float midX = (tx0 + tw * 0.5f) * 16.f, midY = (ty0 + th * 0.48f) * 16.f;
    if (nodeType == NT_SHOP) {
        if (oPeddler >= 0)  { int id = MakeObj(midX - 104.f, midY - 6.f, oPeddler); if (id >= 100000) s_arenaProps.push_back(id); }
        if (oPedTable >= 0) { int id = MakeObj(midX - 104.f, midY + 14.f, oPedTable); if (id >= 100000) s_arenaProps.push_back(id); }
    } else if (nodeType == NT_FORGE) {
        if (oAnvil >= 0)     { int id = MakeObj(midX - 56.f, midY - 16.f, oAnvil); if (id >= 100000) s_arenaProps.push_back(id); }
        if (oCrystal >= 0)   { int id = MakeObj(midX,        midY - 32.f, oCrystal); if (id >= 100000) s_arenaProps.push_back(id); }
        if (oWorkbench >= 0) { int id = MakeObj(midX + 56.f, midY - 16.f, oWorkbench); if (id >= 100000) s_arenaProps.push_back(id); }
    } else if (nodeType == NT_CAMPFIRE) {
        // Use standalone Torch braziers (FlameLight is an internal child object requiring a parent Owner!)
        if (oTorch >= 0)     { int id = MakeObj(midX, midY + 6.f, oTorch); if (id >= 100000) s_arenaProps.push_back(id); }
        if (oAnvil >= 0)     { int id = MakeObj(midX - 58.f, midY - 14.f, oAnvil); if (id >= 100000) s_arenaProps.push_back(id); }
        if (oStatue >= 0)    { int id = MakeObj(midX + 58.f, midY - 14.f, oStatue); if (id >= 100000) s_arenaProps.push_back(id); }
    } else if (nodeType == NT_EVENT) {
        if (oStatue >= 0)    { int id = MakeObj(midX, midY - 22.f, oStatue); if (id >= 100000) s_arenaProps.push_back(id); }
        if (oTorch >= 0)     { int id = MakeObj(midX - 24.f, midY - 18.f, oTorch); if (id >= 100000) s_arenaProps.push_back(id); }
        if (oTorch >= 0)     { int id = MakeObj(midX + 24.f, midY - 18.f, oTorch); if (id >= 100000) s_arenaProps.push_back(id); }
    } else if (nodeType == NT_TREASURE) {
        SpireArenaSpawnChest(midX - 18.f, midY - 26.f, true);
    }
    (void)oFlame;

    // Configure waves vs physical non-combat room stations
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
        // Add in-combat interactive Fountain Shrine & Buff Rune Pad!
        if (nodeType != NT_BOSS) {
            SpireStationsSetupCombatExtras(midX, midY, (tx0 + 2) * 16.f, (tx0 + tw - 2) * 16.f, (ty0 + 2) * 16.f, (ty0 + th - 2) * 16.f);
        }
        SfxPlay("spire_lock", 0.85, 1.0, 0.0);
    } else {
        g_spire.waveCur = g_spire.waveMax = 0;
        g_spire.portalOpen = true;
        g_spire.phase = SP_ARENA_CLEAR;
        if (nodeType == NT_EVENT) SpireStationsSetupEvent(midX, midY);
        else if (nodeType == NT_CAMPFIRE) SpireStationsSetupCampfire(midX, midY);
        else if (nodeType == NT_SHOP) SpireStationsSetupShop(midX, midY);
        else if (nodeType == NT_FORGE) SpireStationsSetupForge(midX, midY);
        else if (nodeType == NT_TREASURE) {
            SpireStationsSpawnRelicPedestals(midX, midY + 18.f, 1, 3, 1);
            SpireShowToast("黄金宝藏房：开启上方原版宝箱，并从中央 3 座遗物底座按 E 任选 1 件！", 220);
        }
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
        }
    }
}

void SpireArenaReset() {
    s_tracked.clear();
    s_spawns.clear();
    s_arenaProps.clear();
    s_warcryActive = 0;
    s_timeWarpFrames = 0;
    g_spire.tx0 = g_spire.ty0 = g_spire.tw = g_spire.th = 0;
    g_spire.portalOpen = false;
}

// 16 Elite Affix runtime behaviors + wave progression + clear trigger
void SpireArenaTick(void* player) {
    if (!g_spire.active || !player) return;
    // Never clamp or tick arena logic before an actual arena has been built (e.g. closing map right after starting/loading a run!)
    bool hasArena = (g_spire.tw >= 10 && g_spire.th >= 10 && g_spire.tx0 > 0 && g_spire.ty0 > 0);
    if (!hasArena) return;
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

    // Tick tracked enemies, elites & bosses (NEVER mutate s_tracked mid-iteration -> queue reinforcements into extraSpawns!)
    int enemyTeam = UnifiedEnemyTeam(player);
    double pTeam = WorldReal(player, V_TEAM, 0);
    int pid = InstId(player);
    std::vector<SpireWaveSpawn> extraSpawns;

    for (size_t i = 0; i < s_tracked.size();) {
        SpireElite e = s_tracked[i]; // value copy prevents any reference invalidation
        void* inst = WorldInst(e.instId);
        double hp = inst ? WorldReal(inst, V_HEALTH, 0) : 0;
        double curTeam = inst ? WorldReal(inst, V_TEAM, enemyTeam) : -999;
        if (!inst || !Alive(inst) || hp <= 0.0 || (int)curTeam == (int)pTeam) {
            // On-death affixes: Splitter & Vengeance (only if actually killed, not charmed)
            if ((int)curTeam != (int)pTeam) {
                if (e.affixes & (1u << AF_SPLITTER)) {
                    for (int k = 0; k < 2; k++) {
                        float sx = e.lx + (k ? 14.f : -14.f);
                        if (sx < minX) sx = minX; if (sx > maxX) sx = maxX;
                        extraSpawns.push_back({sx, e.ly, 18, 0, 0});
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
                    SpireAddCash(20);
                }
            }
            s_tracked.erase(s_tracked.begin() + i);
            continue;
        }

        // Keep every alive enemy strictly inside the arena & off solid pillars so none can get lost/stuck!
        float ex = PosX(inst), ey = PosY(inst);
        if (ex < minX || ex > maxX || ey < minY || ey > maxY) {
            ex = ex < minX ? minX : (ex > maxX ? maxX : ex);
            ey = ey < minY ? minY : (ey > maxY ? maxY : ey);
            SetPos(inst, ex, ey);
        }
        // Periodically enforce unified hostile team & awake aggro (prevents infighting & sleeping!)
        if (s_tick % 30 == (int)(i % 30)) {
            if ((int)curTeam != enemyTeam) SetR(inst, V_TEAM, (double)enemyTeam);
            SetR(inst, V_RESTING, 0);
            SetR(inst, V_BRAIN_REST, 0);
            SetR(inst, V_ATTACK_TARGET, (double)pid);
            SetR(inst, V_CHASE_TARGET, (double)pid);
        }

        e.lx = ex; e.ly = ey;
        if (e.shieldFrames > 0) e.shieldFrames--;

        // Ambient Boss / Affix aura visualization
        if (e.isBoss && s_tick % 14 == 0) {
            int bcol = (e.bossArchetype >= 0 && e.bossArchetype < 8) ? kBossTypes[e.bossArchetype].color : K_CRIMSON;
            FxRing(ex, ey, 12, 24, 16, bcol, 0);
        } else if (e.affixes && s_tick % 18 == 0) {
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
                e.timer1 = 200; // ~3.3s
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
                    double bd = 5.5 * e.dmgMul;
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
                        float bx = ex + cosf(a) * 68.f, by = ey + sinf(a) * 68.f;
                        FxBeam(ex, ey - 6, bx, by - 6, 2.5f, 14, K_PINK, 0);
                    }
                    if (dist < 70.f) DealDamage(inst, player, 4.0 * e.dmgMul, 0);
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
                e.timer2 = 270;
                float dx = ex - px, dy = ey - py, dist = sqrtf(dx * dx + dy * dy);
                if ((e.affixes & (1u << AF_GRAVITY_WELL)) && dist > 20.f && dist < 130.f) {
                    FxRing(ex, ey, 60, 8, 22, K_INDIGO, 0);
                    SetPos(player, px + dx / dist * 20.f, py + dy / dist * 20.f);
                }
            }
            // Mirage at 50% HP (deferred safely into extraSpawns!)
            if ((e.affixes & (1u << AF_MIRAGE)) && !e.mirageDone) {
                double hm = WorldReal(inst, V_HEALTHMAX, 1);
                if (hm > 0 && hp <= hm * 0.5) {
                    e.mirageDone = true;
                    for (int k = 0; k < 2; k++) {
                        float sx = ex + (k ? 20.f : -20.f);
                        if (sx < minX) sx = minX; if (sx > maxX) sx = maxX;
                        extraSpawns.push_back({sx, ey, 24, 0, 0});
                    }
                    FxRing(ex, ey, 4, 32, 20, K_WHITE, 0);
                }
            }
        }

        // 8 Distinct Boss Archetype Signature Mechanics + Phase 2 Overdrive at 50% HP!
        if (e.isBoss) {
            double hm = WorldReal(inst, V_HEALTHMAX, 1);
            if (!e.phase2Done && hm > 0 && hp <= hm * 0.5) {
                e.phase2Done = true;
                e.dmgMul *= 1.25;
                int bcol = (e.bossArchetype >= 0 && e.bossArchetype < 8) ? kBossTypes[e.bossArchetype].color : K_CRIMSON;
                FxRing(ex, ey, 8, 64, 28, bcol, 0);
                FxSparks(ex, ey - 8, 18, 2.8f, 24, bcol, 0, 0.03f);
                SfxPlay("spire_boss", 0.9, 1.15, 0.0);
                // Phase 2 summons 2 themed escorts safely
                for (int k = 0; k < 2; k++) {
                    float sx = ex + (k ? 34.f : -34.f);
                    if (sx < minX) sx = minX; if (sx > maxX) sx = maxX;
                    extraSpawns.push_back({sx, ey, 36, 1, 0});
                }
            }
            int period = e.phase2Done ? 130 : 185;
            if (s_tick % period == 0) {
                float dx = px - ex, dy = py - ey, dist = sqrtf(dx * dx + dy * dy);
                int arch = (e.bossArchetype >= 0 && e.bossArchetype < 8) ? e.bossArchetype : 0;
                switch (arch) {
                case 0: // 猩红骑士王: 重剑冲锋震荡波
                    if (dist > 28.f) {
                        float nx = ex + dx / dist * 56.f, ny = ey + dy / dist * 56.f;
                        if (nx > minX && nx < maxX && ny > minY && ny < maxY) { SetPos(inst, nx, ny); ex = nx; ey = ny; }
                    }
                    FxRing(ex, ey, 8, 72, 20, K_CRIMSON, 0);
                    if (sqrtf((px - ex)*(px - ex) + (py - ey)*(py - ey)) < 74.f) DealDamage(inst, player, 6.0 * e.dmgMul, 0);
                    break;
                case 1: // 烈阳大祭司: 炽阳射线 + 圣光环
                    FxBeam(ex, ey - 8, px, py - 6, 6.0f, 18, K_GOLD, 0);
                    FxRing(px, py, 6, 36, 18, K_GOLD, 0);
                    DealDamage(inst, player, 4.5 * e.dmgMul, 0);
                    break;
                case 2: // 熔炉巨像王: 熔火冲击环
                    FxRing(ex, ey, 8, 86, 24, K_ORANGE, 0);
                    FxSparks(ex, ey, 14, 2.5f, 20, K_ORANGE, 0, 0.04f);
                    if (dist < 88.f) DealDamage(inst, player, 5.5 * e.dmgMul, 0);
                    break;
                case 3: // 冥渊死灵主: 冥魂锁链吸取
                    FxBeam(ex, ey - 6, px, py - 6, 4.0f, 16, K_PURPLE, 0);
                    if (dist < 160.f) { DealDamage(inst, player, 4.5 * e.dmgMul, 0); DealHeal(inst, inst, hm * 0.03); }
                    break;
                case 4: // 时穹魔导使: 相位星环 + 减速领域
                    FxRing(ex, ey, 6, 92, 24, K_CYAN, 0);
                    if (dist < 95.f) { StatusApply(ST_SLOW, player, inst, 90, 0.70); DealDamage(inst, player, 4.2 * e.dmgMul, 0); }
                    break;
                case 5: // 深海潮汐领主: 潮汐漩涡牵引 + 冰霜连击
                    FxRing(ex, ey, 90, 12, 22, K_ICE, 0);
                    if (dist > 22.f && dist < 150.f) SetPos(player, px - dx / dist * 24.f, py - dy / dist * 24.f);
                    if (dist < 90.f) { StatusApply(ST_SLOW, player, inst, 80, 0.75); DealDamage(inst, player, 4.5 * e.dmgMul, 0); }
                    break;
                case 6: // 腐化粘液女皇: 腐化毒浪
                    FxRing(ex, ey, 8, 82, 24, K_GREEN, 0);
                    if (dist < 84.f) { DealDamage(inst, player, 4.8 * e.dmgMul, 0); DealHeal(inst, inst, hm * 0.04); }
                    break;
                case 7: // 结界大魔女: 绯红魔女大法阵 + 结界轰击
                    FxCircleAt(FxFamilyOf("witch"), ex, ey, 2.2f, 44, K_CRIMSON, false, 0);
                    FxBeam(ex, ey - 10, px, py - 6, 5.0f, 16, K_PINK, 0);
                    if (dist < 130.f) DealDamage(inst, player, 5.5 * e.dmgMul, 0);
                    break;
                }
            }
        }

        s_tracked[i] = e;
        i++;
    }
    for (auto& sp : extraSpawns) s_spawns.push_back(sp);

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

            // Grant REAL vanilla cash (Emeralds + Copper Coins) + spawn chests + open Relic Draft
            int nt = g_spire.curNodeType;
            int gold = (24 + g_spire.act * 14);
            if (nt == NT_BIG_COMBAT) gold *= 2;
            if (nt == NT_ELITE) gold = (int)(gold * 1.8);
            if (nt == NT_BIG_ELITE) gold *= 3;
            if (nt == NT_BOSS) gold *= 4;
            if (g_spire.relics[RL_DOUBLE_POUCH] > 0) gold = (int)(gold * (1.0 + 0.35 * g_spire.relics[RL_DOUBLE_POUCH]));
            if (g_spire.loopAffix == LA_BLOOD_MOON) gold = (int)(gold * 1.3);
            if (g_spire.loopAffix == LA_GOLD_FEVER) gold = (int)(gold * 1.6);
            SpireAddCash(gold);

            // Bonus EXP towards level up
            RValue* xp = InstVar(player, V_EXP);
            if (xp && (xp->kind & 0xFFFFFF) == VALUE_REAL) {
                double addXp = (nt == NT_BIG_COMBAT || nt == NT_ELITE) ? 65.0 : (nt == NT_BIG_ELITE || nt == NT_BOSS) ? 120.0 : 35.0;
                xp->real += addXp * (1.0 + 0.25 * g_spire.act);
            }

            float midX = (g_spire.tx0 + g_spire.tw * 0.5f) * 16.f;
            float midY = (g_spire.ty0 + g_spire.th * 0.48f) * 16.f;
            // Spawn PHYSICAL IN-WORLD Relic Pedestals + native Chests instead of slamming a modal GUI!
            if (nt == NT_BIG_COMBAT) {
                SpireArenaSpawnChest(midX - 10.f, midY - 30.f, true);
                SpireStationsSpawnRelicPedestals(midX, midY + 12.f, 1, 4, 1);
                SpireShowToast("大房团战通关！获得双倍钱币与宝箱，走近中央 4 座遗物底座按 E 任选 1 件！", 220);
            } else if (nt == NT_ELITE) {
                SpireArenaSpawnChest(midX - 10.f, midY - 30.f, true);
                SpireStationsSpawnRelicPedestals(midX, midY + 12.f, 2, 3, 1);
                SpireShowToast("精英战通关！走近中央 3 座高阶遗物底座按 E 任选 1 件！", 220);
            } else if (nt == NT_BIG_ELITE) {
                SpireArenaSpawnChest(midX - 28.f, midY - 32.f, true);
                SpireArenaSpawnChest(midX + 12.f, midY - 32.f, true);
                g_spire.freeEnchants++;
                SpireStationsSpawnRelicPedestals(midX, midY + 12.f, 2, 4, 2);
                SpireShowToast("精英大房通关！获得 +1 免费附魔额度，可从中央 4 座遗物底座连选 2 件！", 240);
            } else if (nt == NT_BOSS) {
                double hm = WorldReal(player, V_HEALTHMAX, 100);
                DealHeal(player, player, hm);
                SpireArenaSpawnChest(midX - 30.f, midY - 32.f, true);
                SpireArenaSpawnChest(midX + 12.f, midY - 32.f, true);
                SpireStationsSpawnRelicPedestals(midX, midY + 12.f, 3, 3, 1);
                SpireStationsSpawnBossActPortals(midX, g_spire.portalY);
            } else {
                SpireArenaSpawnChest(midX, midY - 28.f, false);
                SpireStationsSpawnRelicPedestals(midX, midY + 12.f, 0, 3, 1);
                SpireShowToast("房间已清空！走近中央 3 座遗物底座按 E 拾取，随后走北门或按 M 选下一关", 220);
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
        // Draw north exit portal (only when an arena is built, and skip single center portal on Boss Clear since dual Act portals take its place)
        bool hasArena = (g_spire.tw >= 10 && g_spire.th >= 10 && g_spire.tx0 > 0 && g_spire.ty0 > 0);
        bool showSinglePortal = hasArena && !(g_spire.curNodeType == NT_BOSS && g_spire.phase == SP_ARENA_CLEAR);
        if (showSinglePortal) {
            int col = g_spire.portalOpen ? K_GOLD : K_RED;
            int frame = g_spire.portalOpen ? ((s_tick / 8) % 2) : (2 + ((s_tick / 12) % 2));
            if (s_portalSpr >= 0) {
                double sc = g_spire.portalOpen ? 1.15 : 0.75;
                double al = g_spire.portalOpen ? 0.90 : 0.40;
                DrawSpriteExt(nullptr, s_portalSpr, frame, g_spire.portalX, g_spire.portalY, sc, sc, 0, g_spire.portalOpen ? K_WHITE : 0x5555AA, al);
            } else if (s_tick % 16 == 0) {
                FxRing(g_spire.portalX, g_spire.portalY, 4, 18, 16, col, 0);
            }
        }
        // Draw all physical in-world stations (relic pedestals, gear racks, campfire, forge, event runes, dual Act portals)
        SpireStationsDrawWorld();
        // Draw spawn telegraphs
        if (s_warnSpr >= 0) {
            for (auto& sp : s_spawns) {
                DrawSpriteExt(nullptr, s_warnSpr, (s_tick / 6) % 4, sp.x, sp.y, 1.2, 1.2, (s_tick * 4) % 360,
                    sp.tier >= 4 ? K_CRIMSON : (sp.tier == 3 ? K_GOLD : K_CYAN), 0.9);
            }
        }
        // Highlight last <= 3 surviving enemies so the player can always spot stragglers
        if (g_spire.phase == SP_ARENA_FIGHT && s_tracked.size() > 0 && s_tracked.size() <= 3 && s_warnSpr >= 0) {
            for (auto& e : s_tracked) {
                void* inst = WorldInst(e.instId);
                if (!inst || !Alive(inst)) continue;
                DrawSpriteExt(nullptr, s_warnSpr, (s_tick / 8) % 4, PosX(inst), PosY(inst) + 2, 1.15, 1.15, 0, K_RED, 0.55);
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

// Top Boss HP Bar displaying Boss Chinese title, HP ratio, Phase 2 status & active elite affixes
void SpireBossHudDraw(void* self) {
    (void)self;
    if (!g_spire.active || !GmlDrawAvailable()) return;
    for (auto& e : s_tracked) {
        if (!e.isBoss) continue;
        void* inst = WorldInst(e.instId);
        if (!inst || !Alive(inst)) continue;
        double hp = WorldReal(inst, V_HEALTH, 0), hm = WorldReal(inst, V_HEALTHMAX, 1);
        if (hm < 1) hm = 1;
        double pct = hp / hm; if (pct < 0) pct = 0; if (pct > 1) pct = 1;

        double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
        double bx0 = vx + 220, by0 = vy + 36, bw = 436, bh = 28;
        int bcol = (e.bossArchetype >= 0 && e.bossArchetype < 8) ? kBossTypes[e.bossArchetype].color : K_CRIMSON;
        DrawAlpha(0.88); DrawRect(bx0, by0, bx0 + bw, by0 + bh, 0x160C10, false);
        DrawAlpha(0.95); DrawRect(bx0 + 2, by0 + 2, bx0 + 2 + (bw - 4) * pct, by0 + bh - 2, bcol, false);
        DrawAlpha(1.0);  DrawRect(bx0, by0, bx0 + bw, by0 + bh, 0x46D7FF, true);

        int font = HudFont(true); if (font >= 0) DrawSetFont(font);
        char afStr[96] = ""; int m = 0;
        for (int a = 0; a < AF_COUNT; a++) {
            if (e.affixes & (1u << a)) m += snprintf(afStr + m, sizeof afStr - m, "%s%s", m ? "·" : "", SpireAffixName(a));
        }
        char txt[192];
        const char* title = (e.bossArchetype >= 0 && e.bossArchetype < 8) ? kBossTypes[e.bossArchetype].title : "幕底领主";
        snprintf(txt, sizeof txt, "%s%s  %.0f / %.0f  %s",
            title, e.phase2Done ? " (二阶段暴走)" : "", hp, hm, afStr);
        DrawAlign(1, 1);
        DrawText(bx0 + bw * 0.5, by0 + bh * 0.5, txt, 1.0, 0xFFFFFF, 1.0);
        DrawAlign(0, 0);
        break;
    }
}
