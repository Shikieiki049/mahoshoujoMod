#pragma once
// DredMod Endless Spire ("无尽尖塔 · 结界回廊"):
// Slay-the-Spire 12..18-floor branching DAG + Binding-of-Isaac sealed single-room & big-room arenas
// + 42 stackable relics + 16 creative elite affixes + vanilla gear shop/forge/enchantment + Witch Labyrinth acts.

#include <stdint.h>

enum SpirePhase {
    SP_OFF = 0,         // normal vanilla game (Floor 1 spawns the Rift Portal)
    SP_MAP,             // viewing/selecting next node on the Act DAG map
    SP_ARENA_PREP,      // just entered room, brief settle before wave 1 telegraph
    SP_ARENA_FIGHT,     // doors locked, fighting waves / elites / boss
    SP_ARENA_CLEAR,     // enemies dead, chests/loot spawned, exit portal open
    SP_RELIC_DRAFT,     // picking 1 of 3 (or 4) relics after combat/treasure/boss
    SP_EVENT,           // 16 random events choice panel
    SP_CAMPFIRE,        // campfire 4-choice panel
    SP_SHOP,            // Peddler + vanilla gear rack + relic pedestals + services
    SP_FORGE,           // Blacksmith & Enchantment Forge (upgrade / GivePrefix / craft)
    SP_ACT_CHOICE,      // after Boss: choose Next Dungeon Biome or Witch Labyrinth Act
    SP_DEAD,            // permadeath summary overlay -> clears spire_save, updates spire_records.ini
};

enum NodeType {
    NT_COMBAT = 0,      // standard 18x14..22x14 arena (1-2 waves)
    NT_BIG_COMBAT,      // big 28x18 team-fight arena (3 waves, 2x gold/exp, good chest, 4-pick-1 relic)
    NT_ELITE,           // elite 20x14 arena (1-2 affixes, rare/epic relic + gear chest)
    NT_BIG_ELITE,       // big 30x18 bloodbath arena (3-4 waves, dual elites, 2 chests, 2 relic picks + free enchant)
    NT_BOSS,            // act boss throne 26x18 (vanilla Boss or Witch Lord)
    NT_SHOP,            // Peddler + vanilla gear shop + 3 relics + reroll/purify
    NT_FORGE,           // Anvil/Workbench + item upgrade + GivePrefix enchant + 3-pick-1 gear forge
    NT_CAMPFIRE,        // 4 choices: Rest / Quick Temper / Stat Drill / Meditate
    NT_EVENT,           // 16 multi-choice events (Fantasy + Witch Labyrinth)
    NT_TREASURE,        // free golden/gem chest + relic (optional mimic ambush)
    NT_COUNT
};

enum BiomeType {
    BM_CASTLE = 0,      // Castle / Dungeon stone & carpet
    BM_CAVERN,          // Underground Caverns
    BM_FORGE,           // Dwarven Forge
    BM_WATERWORKS,      // Ancient Waterworks
    BM_SEWER,           // Putrid Sewers
    BM_LAB,             // Brass Power Lab
    BM_WITCH_LABYRINTH, // Magical Girl Witch Labyrinth Act (crimson/violet aura, familiars, witch lord)
    BM_COUNT
};

// 16 high-creativity elite affixes (bitmask uint32_t)
enum EliteAffix {
    AF_BERSERK = 0,     // 狂暴: +40% dmg, low HP frenzy
    AF_BULWARK,         // 坚壁: -30% dmg taken, periodic gold shield
    AF_VAMPIRIC,        // 吸血: lifesteal + energy drain
    AF_SWIFT,           // 迅捷: +45% speed + periodic dash
    AF_FROST,           // 寒霜: hits slow + periodic frost ring
    AF_SPLITTER,        // 分裂: splits into 2 mini-clones on death
    AF_THUNDER_ARC,     // 雷鸣电弧: telegraphed lightning bolt every 3.5s
    AF_GRAVITY_WELL,    // 重力漩涡: pulls player gently every 5s
    AF_PHASE_BLINK,     // 相位闪烁: telegraphed flank blink every 4.5s
    AF_BULLET_RING,     // 弹幕万花筒: 8-way rotating arcane ring every 3.5s
    AF_THORN_MAIL,      // 荆棘反甲: retaliatory spike on hit (0.4s icd)
    AF_VENGEANCE,       // 复仇之魂: delayed 1s explosion on death
    AF_WARCRY,          // 战吼统领: aura buffs other enemies +25% dmg / +20% spd
    AF_TIME_WARP,       // 时间扭曲: 4-tile slow zone around self while hastened
    AF_MIRAGE,          // 镜像分身: at 50% HP spawns 2 fragile high-dmg decoys
    AF_WITCH_CURSE,     // 魔女诅咒: applies curse (+corr on MG), big purify + gems on kill
    AF_COUNT
};

// 42 stackable relics
enum RelicId {
    // Common (16): 0..15
    RL_WHETSTONE = 0, RL_ARCANE_LENS, RL_SWIFT_BOOTS, RL_THORN_RING,
    RL_VAMP_FANG, RL_SPARE_FLASK, RL_IRON_CHARM, RL_LIFE_RUBY,
    RL_SPRING_DEW, RL_DOUBLE_POUCH, RL_QUICK_GLASS, RL_SPARK_EMBER,
    RL_FROST_SHARD, RL_CRIT_MONOCLE, RL_LIGHT_CLOAK, RL_SOUL_DUST,
    // Rare (12): 16..27
    RL_CHAIN_CORE, RL_SPLIT_PRISM, RL_BERSERK_BLOOD, RL_GREED_CROWN,
    RL_OVERLOAD_COIL, RL_FROST_NOVA, RL_SHIELD_GEN, RL_BLOOD_CHALICE,
    RL_GRIEF_VESSEL, RL_PURE_SOULGEM, RL_COMBO_BADGE, RL_FAMILIAR_BATON,
    // Epic (6): 28..33
    RL_TWIN_GLASS, RL_PHOENIX_FEATHER, RL_TIME_SPLINTER, RL_CYCLE_SHARD,
    RL_ARCANE_ENGINE, RL_SHADOW_SCYTHE,
    // Boss (5): 34..38
    RL_GLASS_CANNON, RL_ETERNAL_CROWN, RL_WALPURGIS_HEART, RL_SWORD_CORE, RL_GREED_BOX,
    // Curse / Pact (3): 39..41
    RL_BLOOD_PACT, RL_BROKEN_WATCH, RL_GRIEF_CURSE,
    RL_COUNT
};

// Loop global sky/mutator (Act 6+)
enum LoopAffix {
    LA_NONE = 0,
    LA_BLOOD_MOON,      // 血月狂潮: enemies +25% dmg, +30% gold/exp
    LA_MANA_STORM,      // 魔力风暴: -25% energy cost, enemies faster
    LA_HASTE_TRIAL,     // 极速试炼: everyone +25% speed
    LA_WITCH_EROSION,   // 魔女结界侵蚀: +15% dmg dealt & taken, periodic shards
    LA_GOLD_FEVER,      // 黄金狂热: +60% coins, shops +1 slot
    LA_TWIN_ELITES,     // 双生精英潮: elites always bring an extra guard
    LA_COUNT
};

static const int SPIRE_MAX_ROWS = 18;
static const int SPIRE_MAX_COLS = 4;

struct SpireNode {
    int type;               // NodeType
    int visited;            // 0 = unvisited, 1 = visited/cleared
    int nextCount;
    int nextCol[4];         // connected columns on row + 1
};

struct SpireMap {
    int rows;               // 12..18
    int curRow;             // -1 = before row 0
    int curCol;
    SpireNode n[SPIRE_MAX_ROWS][SPIRE_MAX_COLS];
    int colCount[SPIRE_MAX_ROWS];
};

struct SpireElite {
    int instId;
    uint32_t affixes;
    int timer1, timer2;
    int shieldFrames;
    bool mirageDone;
    bool isBoss;
    bool isWitchBoss;
    int bossArchetype;      // 0..7 distinct vanilla-based boss types
    bool phase2Done;        // triggered at 50% HP
    double scaledMaxHp;
    double baseMaxHp;
    double dmgMul;
    float lx, ly;
};

enum StationKind {
    ST_NONE = 0,
    ST_RELIC_PEDESTAL,    // Free relic pick (groupId links mutually-exclusive picks; picksLeft stored on g_spire)
    ST_SHOP_RELIC,        // Buy relic (param1=relicId, cost=copper)
    ST_SHOP_GEAR,         // Buy vanilla gear (param1=itemId, cost=copper)
    ST_SHOP_REROLL,       // Restock shop stations (cost=copper)
    ST_SHOP_HEAL,         // Cleanse corruption + heal 40% (cost=copper)
    ST_SHOP_ATTR,         // Buy +1 attribute point (cost=copper)
    ST_FORGE_UPGRADE,     // Anvil: upgrade selected gear (+15%/lvl); press R to cycle gear, E to upgrade
    ST_FORGE_ENCHANT,     // Enchant crystal: vanilla GivePrefix; press R to cycle gear, E to enchant
    ST_FORGE_CRAFT,       // Furnace: spend 50 copper -> spawns 3 physical ST_CRAFT_PICK gear pedestals
    ST_CRAFT_PICK,        // Pick 1 of 3 forged vanilla items in-world (param1=itemId, groupId)
    ST_CAMP_REST,         // Campfire: heal 50% + full energy + purify
    ST_CAMP_SMITH,        // Whetstone: free +1 upgrade on equipped gear
    ST_CAMP_PRAY,         // Shrine: +2 attr pts + 35 copper
    ST_CAMP_MEDITATE,     // Meditation pad: random owned relic +1 stack + 180 exp
    ST_EVENT_OPTION,      // Physical event choice rune pad (param1=eventId, param2=choiceIdx 0..2, groupId)
    ST_ROOM_FOUNTAIN,     // In-combat side shrine: 1-time heal 25% HP + 40% Energy
    ST_ROOM_BUFF_PAD,     // Floor combat rune: passive +25% damage aura while standing inside
    ST_ACT_PORTAL_NORM,   // Post-Boss left portal: advance to next vanilla dungeon biome (param1=biome)
    ST_ACT_PORTAL_WITCH,  // Post-Boss right portal: advance to Witch Labyrinth Act
};

struct SpireStation {
    float x, y;
    int kind;             // StationKind
    int param1;           // relicId / itemId / eventId / biome
    int param2;           // choiceIdx / rarity
    int cost;             // copper cost (0 = free)
    int groupId;          // >0: mutually-exclusive group (e.g. pick 1 of 3 pedestals / campfire / event)
    int picksLeft;        // for groupId picks (usually 1, or 2 for Big Elite)
    bool used;
    int color;
    char title[64];
    char desc[160];
};

struct SpireWaveSpawn {
    float x, y;
    int delay;              // countdown frames (telegraph 48 -> 0)
    int tier;               // 0 normal, 1 ranged/caster, 2 heavy, 3 elite, 4 boss, 5 witch boss
    uint32_t affixes;
};

struct SpireState {
    bool active;
    bool pendingMenuStart;  // user clicked "New Endless Spire" in main menu
    bool pendingLoad;       // user clicked "Continue Spire" in main menu
    int phase;              // SpirePhase
    int act;                // 1, 2, 3... (Act 6+ = Loop)
    int loopCount;          // 0 for Act 1..5, 1 for Act 6..10, etc.
    int totalCleared;       // total nodes cleared this run
    int totalKills;
    int biome;              // BiomeType
    int loopAffix;          // LoopAffix
    int ascension;          // 0..10
    int freeEnchants;       // granted by Big Elite / events
    bool phoenixUsedAct;    // reset each act
    int castCounter;        // Twin Hourglass (every 4th cast)
    int hitCounter;         // Combo Badge (every 5th hit)
    int timeSplinterTimer;
    int walpurgisTimer;
    double roomShield;      // Shield Generator temp HP shield
    int goldBonusBank;

    // Current arena bounds (in tiles, 16px per tile)
    int tx0, ty0, tw, th;
    int templateId;
    int curNodeType;
    int waveCur, waveMax;
    int prepTimer;
    int clearDelay;
    bool portalOpen;
    float portalX, portalY; // exit portal (north)
    float startX, startY;   // player spawn (south)

    // Floor-1 vanilla Rift Portal
    bool riftPlaced;
    float riftX, riftY;
    bool riftConfirmOpen;

    // Map & Relics
    SpireMap map;
    int relics[RL_COUNT];
    int draftCount;         // 3 or 4
    int draftPicksLeft;     // 1 (or 2 for Big Elite)
    int draftOptions[4];
    int draftTier;          // 0 normal, 1 big, 2 elite, 3 boss

    // Event / Shop / Forge UI state
    int curEventId;
    int eventResultTimer;
    char eventResultText[256];
    int shopRelics[3];
    int shopRelicCost[3];
    bool shopRelicBought[3];
    int shopGearIds[4];
    int shopGearCost[4];
    bool shopGearBought[4];
    int shopRerollCost;
    int forgeSelectedIdx;   // index into scanned player items
    int forgeCraftIds[3];
    bool forgeCraftReady;
    bool campfireDone;
    int mapScrollY;
    int pendingEnterRow;
    int pendingEnterCol;
    char toastText[192];
    int toastTimer;
    bool roomBuffActive;    // standing on an in-room combat buff rune (+25% damage)
    int nextNormalBiome;    // offered by left post-Boss portal

    // Meta records (persisted in DredMod/spire_records.ini)
    int bestAct;
    int bestNodes;
    int bestKills;
    int maxAscensionUnlocked;
    int totalRuns;
    int discoveredRelics[RL_COUNT];
    bool hasSpireSave;
    int savedAct;
    int savedNodes;
};

extern SpireState g_spire;

// Core lifecycle (spire.cpp)
void SpireInit();
void SpireTick(void* player);
void SpireGui(void* camSelf);
void SpireWorldDraw(void* self);
void SpireSave(const char* sideIni);
void SpireLoad(const char* sideIni);
void SpireReset();
void SpireStartNewRun(void* player, bool keepPlayer);
void SpireRequestNode(int row, int col);
void SpireEnterNode(int row, int col);
void SpireFinishNode();
void SpireOnPlayerDeath(void* player);
void SpireLogRecords();
void SpireSaveRecords();
void SpireLoadRecords();

// Arena & enemies (spire_arena.cpp)
bool SpireArenaBuild(void* player, int nodeType, int biome, int act, int nodeIdx);
void SpireArenaTick(void* player);
void SpireArenaDrawWorld();
void SpireArenaClearEnemiesForTest();
void SpireArenaSpawnChest(float x, float y, bool gem);
int SpireArenaAliveCount();
double SpireEnemyDamageMul(void* attacker, void* target);
void SpireArenaOnEnemyHit(void* target, void* attacker, double dmg);
void SpireArenaOnEnemyKill(void* player, void* enemy);
void SpireArenaReset();
const char* SpireBiomeName(int biome);
const char* SpireAffixName(int af);

// Map (spire_map.cpp)
void SpireMapGenerate(int act, int seed);
void SpireMapDraw(void* self);
void SpireActChoiceDraw(void* self);
const char* SpireNodeName(int nt);

// Relics (spire_relics.cpp)
const char* SpireRelicName(int id);
const char* SpireRelicDesc(int id);
int SpireRelicRarity(int id); // 0 common, 1 rare, 2 epic, 3 boss, 4 curse
void SpireRelicGrant(int id, int count = 1);
void SpireRelicOpenDraft(int tier, int optionsCount, int picksCount);
void SpireRelicDraftDraw(void* self);
void SpireRelicHudDraw(void* self);
double SpireRelicDamageMul(void* player, bool byPlayer, bool toPlayer, bool spell, bool dot);
double SpireRelicStatBonus(void* player, int statKind); // 0 STR, 1 DEF, 2 SPD, 3 CON, 4 INT, 5 ENG
double SpireRelicReachBonus(void* player);
double SpireRelicSpeedMul(void* player);
double SpireRelicEnergyCostMul(void* player);
double SpireRelicCorrGainMul();
double SpireRelicCorrPurifyMul();
double SpireRelicHealMul();
bool SpireRelicPreventDeath(void* player);
void SpireRelicOnHit(void* player, void* target, bool spell, bool dot, double dmg);
void SpireRelicOnKill(void* player, void* enemy);
void SpireRelicOnCast(void* player, int ab);
void SpireRelicOnRoomStart(void* player);
void SpireRelicOnRoomClear(void* player);
void SpireRelicTick(void* player);

// Events, Shop, Forge, Campfire (spire_events.cpp)
void SpireEventOpen();
void SpireEventDraw(void* self);
void SpireCampfireOpen();
void SpireCampfireDraw(void* self);
void SpireShopOpen();
void SpireShopDraw(void* self);
void SpireForgeOpen();
void SpireForgeDraw(void* self);
void SpireItemUpgradeInit();
double SpireItemBonusMul(void* itemInst);
double SpireGetCash();
bool SpireSpendCash(double copper);
void SpireAddCash(double copper);
void SpireFormatCash(double copper, char* buf, int sz);
void SpireBossHudDraw(void* self);
void SpireShowToast(const char* msg, int frames = 150);
// In-world physical room stations (spire_events.cpp)
void SpireStationsClear();
void SpireStationsSpawnRelicPedestals(float cx, float cy, int tier, int count, int picks);
void SpireStationsSetupShop(float cx, float cy);
void SpireStationsSetupForge(float cx, float cy);
void SpireStationsSetupCampfire(float cx, float cy);
void SpireStationsSetupEvent(float cx, float cy);
void SpireStationsSetupCombatExtras(float cx, float cy, float minX, float maxX, float minY, float maxY);
void SpireStationsSpawnBossActPortals(float cx, float portalY);
void SpireStationsTick(void* player);
void SpireStationsDrawWorld();
void SpireStationsHudDraw(void* camSelf);
int  SpireStationsCount();
bool SpireStationsInteractNearest(void* player);
void SpireAdvanceAct(int newBiome);
