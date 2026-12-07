// DredMod Endless Spire: 42 stackable Relics (Fantasy Dungeon + Witch Labyrinth dual-compatible),
// 3/4-pick-1 Draft UI, HUD Relic Bar & combat/stat/cast/kill hooks.
#include "spire.h"
#include "gml.h"
#include "status.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

RValue* InstVar(void* inst, int slot);
RValue* GlobalSlot(int slot);
int InstId(void* inst);
void* PlayerInst();
float PosX(void* inst); float PosY(void* inst);
bool IsEnemy(void* inst); bool Alive(void* inst);
int EnemiesNear(float x, float y, float r, void** out, int max);
double WorldReal(void* inst, int slot, double def);
void DealDamage(void* attacker, void* target, double amount, int type);
void DealHeal(void* healer, void* target, double amount);
void MagicAddCorruptionPct(double pct);
void MagicAddEnergyPct(void* p, double pct);
bool PlayerOwnsClass(int id);
int NanohaClassId();
void DrawAlpha(double a);
void DrawAlign(int h, int v);
void DrawRect(double x1, double y1, double x2, double y2, int col, bool outline);
void DrawText(double x, double y, const char* s, double scale, int col, double alpha);
void DrawSetFont(int id);
int HudFont(bool cjk);
void GuiVisibleRect(double* x0, double* y0, double* w, double* h);
bool MouseGui(double* x, double* y);
bool MousePressed(int btn);
void MouseClear(int btn);
bool GmlDrawAvailable();
bool InputAvailable();
int NanohaSprite(const char* name);
void DrawSpriteExt(void* self, int spr, int sub, double x, double y, double xs, double ys, double rot, int col, double alpha);
bool DrawSpriteAvailable();
void DrawNativeTip(void* self, const char* text, double x, double y);
void FxRing(float x, float y, float r0, float r1, int dur, int col, int delay);
void FxBeam(float x0, float y0, float x1, float y1, float width, int dur, int col, int delay);
void FxSparks(float x, float y, int n, float speed, int dur, int col, int delay, float grav);
void SfxPlay(const char* name, double gain, double pitch, double vary);

enum { G_COINS = 44, V_HEALTH = 861, V_HEALTHMAX = 862, V_ENERGY = 698, V_ENERGYMAX = 705 };

struct RelicDef { const char* name; const char* desc; int rarity; }; // 0 common, 1 rare, 2 epic, 3 boss, 4 curse
static const RelicDef kRelics[RL_COUNT] = {
    // Common 0..15
    {"锋利磨刀石", "普攻与武器伤害 +15%（可叠加）", 0},
    {"奥术聚焦镜", "法术技能伤害 +15%（可叠加）", 0},
    {"疾风短靴", "移动速度 +10%（可叠加）", 0},
    {"荆棘指环", "受击时反伤攻击者 30% 伤害", 0},
    {"吸血鬼獠牙", "每次击杀回复 4% 最大生命", 0},
    {"备用魔力瓶", "ENG +3，能量续航增强", 0},
    {"铁皮护符", "DEF 防御 +2（可叠加）", 0},
    {"生命红宝石", "CON 体质 +2（提高生命上限）", 0},
    {"晨露圣瓶", "每次清房回复 12% 最大生命", 0},
    {"双倍钱袋", "房间通关金币奖励 +35%", 0},
    {"迅捷沙漏", "SPD +2 且施法能量消耗 -8%", 0},
    {"溅射火星", "攻击命中 25% 触发小范围烈焰爆裂", 0},
    {"寒霜碎片", "攻击命中 25% 使目标减速 2 秒", 0},
    {"精准单片镜", "攻击与法术 15% 触发 1.6 倍暴击", 0},
    {"轻盈斗篷", "受到的所有伤害 -8%（可叠加）", 0},
    {"灵魂微尘", "清房净化 12% 污浊；非魔法少女改为回复 25% 能量", 0},
    // Rare 16..27
    {"连锁闪电核", "命中 30% 向周围 2 名敌人弹射雷弧", 1},
    {"分裂棱镜", "命中 25% 向四周迸发 3 道奥术弹片", 1},
    {"狂战士之血", "每损失 10% 生命，全伤害 +8%", 1},
    {"贪婪皇冠", "每持有 50 金币全伤害 +3%（上限 +60%）", 1},
    {"过载线圈", "施法消耗 +10% 能量，换取法术伤害 +32%", 1},
    {"霜冻新星戒", "受击释放寒冰冲击波，减速并伤害周围敌人", 1},
    {"护盾发生器", "进入战斗房获得 25% 最大生命的临时护盾", 1},
    {"吸血圣杯", "造成的所有直接伤害吸取 3% 生命", 1},
    {"悲叹之种容器", "魔法少女污浊增速 -25%；全职业施法回复 4% 能量", 1},
    {"纯洁灵魂宝石", "魔法少女净化效率 +50%；全职业受到治疗 +35%", 1},
    {"疾风连击徽", "每第 5 次命中触发一次额外光刃斩击", 1},
    {"使魔指挥棒", "召唤物与使魔伤害/续航大幅提升，INT +3", 1},
    // Epic 28..33
    {"双生沙漏", "每第 4 次释放主动技能触发强力余波爆发", 2},
    {"不死鸟羽毛", "每幕抵挡 1 次致命伤，回复 50% 生命并引发全屏烈焰", 2},
    {"时间裂片", "每 10 秒展开时滞结界，减速附近所有敌人", 2},
    {"圆环之理碎片", "清房永久获得 +1 全属性加成（可累积）", 2},
    {"魔导永动机", "每次击杀返还 15% 最大能量", 2},
    {"暗影收割镰", "命中生命低于 22% 的非 Boss 敌人直接斩杀", 2},
    // Boss 34..38
    {"玻璃大炮", "【Boss核心】全伤害 +75%，但受到伤害 +35%", 3},
    {"永恒王冠", "【Boss核心】每幕全属性 +3，但敌人生命 +20%", 3},
    {"魔女之夜之心", "【Boss核心】法术 +50%，每 6 秒向周围轰落结界弹幕", 3},
    {"圣剑共鸣核", "【Boss核心】近战范围 +8，近战伤害 +45%，挥砍释放剑气", 3},
    {"贪婪魔盒", "【Boss核心】每清完一房额外赠 1 件普通遗物，但商店涨价", 3},
    // Curse / Pact 39..41
    {"嗜血契约", "【契约】全伤害 +35% 且吸血 +3%，但清房不再自动回血", 4},
    {"破碎怀表", "【契约】移速 +25% 减耗 20%，但受击额外承受 15% 伤害", 4},
    {"悲叹诅咒", "【契约】INT/ENG 各 +5，但魔法少女污浊获取 +25%", 4},
};

static int RarityColor(int r) {
    // BGR
    switch (r) {
    case 0: return 0xDCDCDC; // Common
    case 1: return 0xFFE650; // Rare cyan-gold
    case 2: return 0xDC64FF; // Epic purple
    case 3: return 0x46D7FF; // Boss gold
    case 4: return 0x503CE6; // Curse crimson
    default: return 0xFFFFFF;
    }
}
static const char* RarityLabel(int r) {
    static const char* kR[5] = {"普通", "稀有", "史诗", "Boss核心", "契约"};
    return r >= 0 && r < 5 ? kR[r] : "";
}

const char* SpireRelicName(int id) { return id >= 0 && id < RL_COUNT ? kRelics[id].name : ""; }
const char* SpireRelicDesc(int id) { return id >= 0 && id < RL_COUNT ? kRelics[id].desc : ""; }
int SpireRelicRarity(int id) { return id >= 0 && id < RL_COUNT ? kRelics[id].rarity : 0; }

static int s_cycleShardStacks; // accumulated all-stat bonus from RL_CYCLE_SHARD

void SpireRelicGrant(int id, int count) {
    if (id < 0 || id >= RL_COUNT || count <= 0) return;
    g_spire.relics[id] += count;
    g_spire.discoveredRelics[id] = 1;
    Log("SPIRE: granted relic %d (%s) x%d (total %d)", id, kRelics[id].name, count, g_spire.relics[id]);
}

static int RollRelicForTier(int tier, const int* avoid, int avoidN) {
    for (int tries = 0; tries < 80; tries++) {
        int id = 0;
        if (tier == 3) {
            id = RL_GLASS_CANNON + (rand() % 5); // Boss core
        } else if (tier == 2) {
            int r = rand() % 100;
            id = (r < 55) ? (RL_CHAIN_CORE + rand() % 12) : (RL_TWIN_GLASS + rand() % 6);
        } else if (tier == 1) {
            int r = rand() % 100;
            id = (r < 40) ? (rand() % 16) : (r < 85 ? (RL_CHAIN_CORE + rand() % 12) : (RL_TWIN_GLASS + rand() % 6));
        } else {
            int r = rand() % 100;
            id = (r < 72) ? (rand() % 16) : (r < 95 ? (RL_CHAIN_CORE + rand() % 12) : (RL_TWIN_GLASS + rand() % 6));
        }
        bool dup = false;
        for (int i = 0; i < avoidN; i++) if (avoid[i] == id) { dup = true; break; }
        if (!dup) return id;
    }
    return rand() % 16;
}

void SpireRelicOpenDraft(int tier, int optionsCount, int picksCount) {
    if (optionsCount < 3) optionsCount = 3;
    if (optionsCount > 4) optionsCount = 4;
    g_spire.draftTier = tier;
    g_spire.draftCount = optionsCount;
    g_spire.draftPicksLeft = picksCount < 1 ? 1 : picksCount;
    for (int i = 0; i < optionsCount; i++) {
        g_spire.draftOptions[i] = RollRelicForTier(tier, g_spire.draftOptions, i);
    }
    g_spire.phase = SP_RELIC_DRAFT;
    SfxPlay("spire_relic_open", 0.85, 1.0, 0.0);
}

void SpireRelicDraftDraw(void* self) {
    if (!GmlDrawAvailable() || !InputAvailable()) return;
    double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
    double mx = -1, my = -1; MouseGui(&mx, &my);

    int n = g_spire.draftCount; if (n < 3) n = 3; if (n > 4) n = 4;
    double cw = n == 4 ? 220 : 250, ch = 260, gap = 18;
    double totalW = n * cw + (n - 1) * gap;
    double sx = vx + (vw - totalW) * 0.5, sy = vy + (vh - ch) * 0.5 + 10;

    DrawAlpha(0.80); DrawRect(vx, vy, vx + vw, vy + vh, 0x0C0A10, false);
    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(1, 0);
    char hdr[128];
    snprintf(hdr, sizeof hdr, "选择 1 件遗物（剩余可选 %d 次）%s",
        g_spire.draftPicksLeft, g_spire.draftTier == 3 ? " — Boss 核心遗物！" : "");
    DrawText(vx + vw * 0.5, sy - 54, hdr, 1.6, 0x46D7FF, 1.0);

    static int s_relSpr = -2;
    if (s_relSpr == -2) s_relSpr = NanohaSprite("spire_relics_spr");

    for (int i = 0; i < n; i++) {
        int id = g_spire.draftOptions[i];
        int rar = SpireRelicRarity(id);
        int col = RarityColor(rar);
        double x = sx + i * (cw + gap);
        bool over = (mx >= x && mx <= x + cw && my >= sy && my <= sy + ch);

        DrawAlpha(0.96);
        DrawRect(x, sy, x + cw, sy + ch, over ? 0x362C24 : 0x1E1A18, false);
        DrawAlpha(1.0);
        DrawRect(x, sy, x + cw, sy + ch, over ? 0xFFFFFF : col, true);
        DrawRect(x + 3, sy + 3, x + cw - 3, sy + ch - 3, col, true);

        // Icon box
        double ix = x + cw * 0.5, iy = sy + 50;
        DrawRect(ix - 24, iy - 24, ix + 24, iy + 24, 0x121014, false);
        DrawRect(ix - 24, iy - 24, ix + 24, iy + 24, col, true);
        if (s_relSpr >= 0 && DrawSpriteAvailable()) {
            DrawSpriteExt(self, s_relSpr, id, ix, iy, 2.5, 2.5, 0, 0xFFFFFF, 1.0);
        } else {
            DrawAlign(1, 1);
            char sym[8]; snprintf(sym, sizeof sym, "#%d", id + 1);
            DrawText(ix, iy, sym, 1.2, col, 1.0);
        }

        DrawAlign(1, 0);
        DrawText(ix, sy + 84, RarityLabel(rar), 1.0, col, 0.95);
        DrawText(ix, sy + 106, SpireRelicName(id), 1.35, 0xFFFFFF, 1.0);
        // Simple 2-line wrap for description
        const char* d = SpireRelicDesc(id);
        size_t len = strlen(d);
        if (len > 36) {
            size_t cut = 36;
            while (cut < len && (d[cut] & 0xC0) == 0x80) cut++; // UTF-8 safe
            char l1[128] = {}; memcpy(l1, d, cut < 127 ? cut : 127);
            DrawText(ix, sy + 142, l1, 1.05, 0xD8D8D8, 1.0);
            DrawText(ix, sy + 166, d + cut, 1.05, 0xD8D8D8, 1.0);
        } else {
            DrawText(ix, sy + 150, d, 1.05, 0xD8D8D8, 1.0);
        }
        if (g_spire.relics[id] > 0) {
            char st[32]; snprintf(st, sizeof st, "已持有 x%d", g_spire.relics[id]);
            DrawText(ix, sy + 196, st, 1.0, 0x64FF8C, 0.95);
        }
        DrawText(ix, sy + ch - 30, over ? ">>> 点击领取 <<<" : "点击选择", 1.15, col, 1.0);

        if (over && MousePressed(1)) {
            MouseClear(1);
            SpireRelicGrant(id, 1);
            SfxPlay("spire_relic_pick", 0.9, 1.0, 0.0);
            if (--g_spire.draftPicksLeft > 0) {
                SpireRelicOpenDraft(g_spire.draftTier, g_spire.draftCount, g_spire.draftPicksLeft);
            } else {
                SpireFinishNode();
            }
            return;
        }
    }

    // Skip button (+25 gold)
    double skx = vx + vw * 0.5 - 70, sky = sy + ch + 18;
    bool overSk = (mx >= skx && mx <= skx + 140 && my >= sky && my <= sky + 30);
    DrawRect(skx, sky, skx + 140, sky + 30, overSk ? 0x3C3024 : 0x201A16, false);
    DrawRect(skx, sky, skx + 140, sky + 30, 0x888888, true);
    DrawAlign(1, 1); DrawText(skx + 70, sky + 15, "跳过 (+25 金币)", 1.05, 0xDDDDDD, 1.0);
    if (overSk && MousePressed(1)) {
        MouseClear(1);
        if (RValue* c = GlobalSlot(G_COINS)) if ((c->kind & 0xFFFFFF) == VALUE_REAL) c->real += 25;
        SpireFinishNode();
    }
    DrawAlign(0, 0);
}

void SpireRelicHudDraw(void* self) {
    if (!g_spire.active || !GmlDrawAvailable()) return;
    double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
    double mx = -1, my = -1; MouseGui(&mx, &my);
    static int s_relSpr = -2;
    if (s_relSpr == -2) s_relSpr = NanohaSprite("spire_relics_spr");

    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    double x = vx + 14, y = vy + 64;
    int hov = -1; double hx = 0, hy = 0;
    int shown = 0;
    for (int id = 0; id < RL_COUNT; id++) {
        if (g_spire.relics[id] <= 0) continue;
        double rx = x + (shown % 12) * 28, ry = y + (shown / 12) * 28;
        int col = RarityColor(SpireRelicRarity(id));
        DrawAlpha(0.9);
        DrawRect(rx, ry, rx + 24, ry + 24, 0x1A1614, false);
        DrawRect(rx, ry, rx + 24, ry + 24, col, true);
        DrawAlpha(1.0);
        if (s_relSpr >= 0 && DrawSpriteAvailable()) {
            DrawSpriteExt(self, s_relSpr, id, rx + 12, ry + 12, 1.25, 1.25, 0, 0xFFFFFF, 1.0);
        } else {
            DrawAlign(1, 1);
            char b[8]; snprintf(b, sizeof b, "%d", id + 1);
            DrawText(rx + 12, ry + 12, b, 0.85, col, 1.0);
        }
        if (g_spire.relics[id] > 1) {
            DrawAlign(2, 2);
            char sb[8]; snprintf(sb, sizeof sb, "%d", g_spire.relics[id]);
            DrawText(rx + 23, ry + 24, sb, 0.85, 0x64FF8C, 1.0);
        }
        if (mx >= rx && mx <= rx + 24 && my >= ry && my <= ry + 24) { hov = id; hx = rx; hy = ry; }
        shown++;
    }
    if (hov >= 0) {
        char tip[256];
        snprintf(tip, sizeof tip, "%s (x%d) 【%s】#%s",
            SpireRelicName(hov), g_spire.relics[hov], RarityLabel(SpireRelicRarity(hov)), SpireRelicDesc(hov));
        DrawNativeTip(self, tip, hx, hy + 28);
    }
    DrawAlign(0, 0);
}

// ---- Combat & Stat Hooks ----
double SpireRelicDamageMul(void* player, bool byPlayer, bool toPlayer, bool spell, bool dot) {
    if (!g_spire.active || !player) return 1.0;
    double m = 1.0;
    const int* r = g_spire.relics;
    if (byPlayer) {
        if (!spell && !dot && r[RL_WHETSTONE]) m *= 1.0 + 0.15 * r[RL_WHETSTONE];
        if (spell && r[RL_ARCANE_LENS]) m *= 1.0 + 0.15 * r[RL_ARCANE_LENS];
        if (spell && r[RL_OVERLOAD_COIL]) m *= 1.0 + 0.32 * r[RL_OVERLOAD_COIL];
        if (spell && r[RL_WALPURGIS_HEART]) m *= 1.0 + 0.50 * r[RL_WALPURGIS_HEART];
        if (!spell && !dot && r[RL_SWORD_CORE]) m *= 1.0 + 0.45 * r[RL_SWORD_CORE];
        if (r[RL_GLASS_CANNON]) m *= 1.0 + 0.75 * r[RL_GLASS_CANNON];
        if (r[RL_BLOOD_PACT]) m *= 1.0 + 0.35 * r[RL_BLOOD_PACT];
        if (r[RL_BERSERK_BLOOD]) {
            double hp = WorldReal(player, V_HEALTH, 100), hm = WorldReal(player, V_HEALTHMAX, 100);
            double lostPct = hm > 0 ? (1.0 - hp / hm) * 100.0 : 0;
            if (lostPct > 0) m *= 1.0 + (lostPct / 10.0) * 0.08 * r[RL_BERSERK_BLOOD];
        }
        if (r[RL_GREED_CROWN]) {
            RValue* c = GlobalSlot(G_COINS);
            double coins = (c && (c->kind & 0xFFFFFF) == VALUE_REAL) ? c->real : 0;
            double b = (int)(coins / 50.0) * 0.03 * r[RL_GREED_CROWN];
            if (b > 0.60 * r[RL_GREED_CROWN]) b = 0.60 * r[RL_GREED_CROWN];
            m *= 1.0 + b;
        }
        if (!dot && r[RL_CRIT_MONOCLE]) {
            int chance = 15 * r[RL_CRIT_MONOCLE]; if (chance > 75) chance = 75;
            if ((rand() % 100) < chance) m *= 1.6;
        }
        if (g_spire.loopAffix == LA_WITCH_EROSION) m *= 1.15;
        if (g_spire.roomBuffActive) m *= 1.25;
    }
    if (toPlayer) {
        if (r[RL_LIGHT_CLOAK]) {
            double red = 1.0 - 0.08 * r[RL_LIGHT_CLOAK]; if (red < 0.4) red = 0.4;
            m *= red;
        }
        if (r[RL_GLASS_CANNON]) m *= 1.0 + 0.35 * r[RL_GLASS_CANNON];
        if (r[RL_BROKEN_WATCH]) m *= 1.0 + 0.15 * r[RL_BROKEN_WATCH];
        if (g_spire.roomShield > 0) {
            // Absorb partial hit into room shield
            g_spire.roomShield -= 4.0;
            if (g_spire.roomShield < 0) g_spire.roomShield = 0;
            m *= 0.25;
        }
    }
    return m;
}

double SpireRelicStatBonus(void* player, int statKind) {
    if (!g_spire.active || !player) return 0;
    const int* r = g_spire.relics;
    double add = 0;
    // Universal all-stat sources
    add += s_cycleShardStacks;
    if (r[RL_ETERNAL_CROWN]) add += 3.0 * g_spire.act * r[RL_ETERNAL_CROWN];
    switch (statKind) {
    case 0: break; // STR
    case 1: add += 2.0 * r[RL_IRON_CHARM]; break; // DEF
    case 2: add += 2.0 * r[RL_QUICK_GLASS]; break; // SPD
    case 3: add += 2.0 * r[RL_LIFE_RUBY]; break; // CON
    case 4: add += 3.0 * r[RL_FAMILIAR_BATON] + 5.0 * r[RL_GRIEF_CURSE]; break; // INT
    case 5: add += 3.0 * r[RL_SPARE_FLASK] + 5.0 * r[RL_GRIEF_CURSE]; break; // ENG
    }
    return add;
}

double SpireRelicReachBonus(void* player) {
    if (!g_spire.active || !player) return 0;
    return 8.0 * g_spire.relics[RL_SWORD_CORE];
}

double SpireRelicSpeedMul(void* player) {
    if (!g_spire.active || !player) return 1.0;
    double m = 1.0 + 0.10 * g_spire.relics[RL_SWIFT_BOOTS] + 0.25 * g_spire.relics[RL_BROKEN_WATCH];
    if (g_spire.loopAffix == LA_HASTE_TRIAL) m *= 1.25;
    return m;
}

double SpireRelicEnergyCostMul(void* player) {
    if (!g_spire.active || !player) return 1.0;
    double m = 1.0;
    if (g_spire.relics[RL_QUICK_GLASS]) m *= pow(0.92, g_spire.relics[RL_QUICK_GLASS]);
    if (g_spire.relics[RL_BROKEN_WATCH]) m *= pow(0.80, g_spire.relics[RL_BROKEN_WATCH]);
    if (g_spire.relics[RL_OVERLOAD_COIL]) m *= 1.0 + 0.10 * g_spire.relics[RL_OVERLOAD_COIL];
    if (g_spire.loopAffix == LA_MANA_STORM) m *= 0.75;
    if (m < 0.25) m = 0.25;
    return m;
}

double SpireRelicCorrGainMul() {
    if (!g_spire.active) return 1.0;
    double m = 1.0;
    if (g_spire.relics[RL_GRIEF_VESSEL]) m *= pow(0.75, g_spire.relics[RL_GRIEF_VESSEL]);
    if (g_spire.relics[RL_GRIEF_CURSE]) m *= 1.0 + 0.25 * g_spire.relics[RL_GRIEF_CURSE];
    if (g_spire.relics[RL_WALPURGIS_HEART]) m *= 1.0 + 0.30 * g_spire.relics[RL_WALPURGIS_HEART];
    return m;
}

double SpireRelicCorrPurifyMul() {
    if (!g_spire.active) return 1.0;
    return 1.0 + 0.50 * g_spire.relics[RL_PURE_SOULGEM];
}

double SpireRelicHealMul() {
    if (!g_spire.active) return 1.0;
    return 1.0 + 0.35 * g_spire.relics[RL_PURE_SOULGEM];
}

bool SpireRelicPreventDeath(void* player) {
    if (!g_spire.active || !player) return false;
    if (g_spire.relics[RL_PHOENIX_FEATHER] > 0 && !g_spire.phoenixUsedAct) {
        g_spire.phoenixUsedAct = true;
        double hm = WorldReal(player, V_HEALTHMAX, 100);
        RValue* h = InstVar(player, V_HEALTH);
        if (h) { h->kind = VALUE_REAL; h->real = hm * 0.5; }
        float px = PosX(player), py = PosY(player);
        FxRing(px, py, 8, 96, 30, 0x3C96FF, 0);
        FxSparks(px, py, 20, 3.0f, 26, 0x46D7FF, 0, 0.03f);
        void* en[24]; int n = EnemiesNear(px, py, 140.f, en, 24);
        for (int i = 0; i < n; i++) DealDamage(player, en[i], hm * 0.4, 0);
        Log("SPIRE: Phoenix Feather prevented death! HP restored to %.0f", hm * 0.5);
        return true;
    }
    return false;
}

void SpireRelicOnHit(void* player, void* target, bool spell, bool dot, double dmg) {
    if (!g_spire.active || !player || !target || dot) return;
    static int s_guard;
    if (s_guard) return;
    const int* r = g_spire.relics;
    float tx = PosX(target), ty = PosY(target);

    // Lifesteal: Blood Chalice & Blood Pact
    double steal = 0.03 * (r[RL_BLOOD_CHALICE] + r[RL_BLOOD_PACT]);
    if (steal > 0 && dmg > 0) DealHeal(player, player, dmg * steal);

    // Frost Shard
    if (r[RL_FROST_SHARD] && (rand() % 100) < 25 * r[RL_FROST_SHARD]) StatusApply(ST_SLOW, target, player, 120, 0.72);

    // Shadow Scythe execute (<22% HP)
    if (r[RL_SHADOW_SCYTHE]) {
        double hp = WorldReal(target, V_HEALTH, 1), hm = WorldReal(target, V_HEALTHMAX, 1);
        if (hm > 0 && hp > 0 && hp < hm * 0.22 && hm < 2000) {
            s_guard++; DealDamage(player, target, hp + 50, 0); s_guard--;
            FxSparks(tx, ty - 6, 8, 2.2f, 14, 0xC850FF, 0, 0.04f);
            return;
        }
    }

    // Spark Ember AoE burst
    if (r[RL_SPARK_EMBER] && (rand() % 100) < 25) {
        FxRing(tx, ty, 4, 28, 12, 0x3C96FF, 0);
        void* en[12]; int n = EnemiesNear(tx, ty, 36.f, en, 12);
        s_guard++;
        for (int i = 0; i < n; i++) DealDamage(player, en[i], dmg * 0.35 * r[RL_SPARK_EMBER], 0);
        s_guard--;
    }

    // Chain Lightning Core
    if (r[RL_CHAIN_CORE] && (rand() % 100) < 30) {
        void* en[12]; int n = EnemiesNear(tx, ty, 84.f, en, 12);
        int jumped = 0;
        s_guard++;
        for (int i = 0; i < n && jumped < 2 * r[RL_CHAIN_CORE]; i++) {
            if (en[i] == target) continue;
            FxBeam(tx, ty - 6, PosX(en[i]), PosY(en[i]) - 6, 2.5f, 10, 0x80F0FF, 0);
            DealDamage(player, en[i], dmg * 0.45, 0);
            jumped++;
        }
        s_guard--;
    }

    // Split Prism
    if (r[RL_SPLIT_PRISM] && (rand() % 100) < 25) {
        void* en[12]; int n = EnemiesNear(tx, ty, 72.f, en, 12);
        s_guard++;
        for (int i = 0; i < n && i < 3; i++) {
            FxBeam(tx, ty - 6, PosX(en[i]), PosY(en[i]) - 6, 2.0f, 8, 0xC878FF, 0);
            DealDamage(player, en[i], dmg * 0.30 * r[RL_SPLIT_PRISM], 0);
        }
        s_guard--;
    }

    // Combo Badge (every 5th hit)
    if (r[RL_COMBO_BADGE]) {
        if (++g_spire.hitCounter >= 5) {
            g_spire.hitCounter = 0;
            FxRing(tx, ty, 4, 22, 10, 0xFFE650, 0);
            s_guard++; DealDamage(player, target, dmg * 0.65 * r[RL_COMBO_BADGE], 0); s_guard--;
        }
    }
    (void)spell;
}

void SpireRelicOnKill(void* player, void* enemy) {
    if (!g_spire.active || !player) return;
    if (g_spire.relics[RL_VAMP_FANG]) {
        double hm = WorldReal(player, V_HEALTHMAX, 100);
        DealHeal(player, player, hm * 0.04 * g_spire.relics[RL_VAMP_FANG]);
    }
    if (g_spire.relics[RL_ARCANE_ENGINE]) {
        MagicAddEnergyPct(player, 15.0 * g_spire.relics[RL_ARCANE_ENGINE]);
    }
    (void)enemy;
}

void SpireRelicOnCast(void* player, int ab) {
    if (!g_spire.active || !player) return;
    if (g_spire.relics[RL_GRIEF_VESSEL]) MagicAddEnergyPct(player, 4.0 * g_spire.relics[RL_GRIEF_VESSEL]);
    if (g_spire.relics[RL_TWIN_GLASS]) {
        if (++g_spire.castCounter >= 4) {
            g_spire.castCounter = 0;
            float px = PosX(player), py = PosY(player);
            FxRing(px, py, 6, 80, 20, 0xFFE650, 0);
            void* en[16]; int n = EnemiesNear(px, py, 100.f, en, 16);
            double intel = WorldReal(player, 944, 10);
            for (int i = 0; i < n; i++) DealDamage(player, en[i], intel * 1.2 * g_spire.relics[RL_TWIN_GLASS], 0);
        }
    }
    (void)ab;
}

void SpireRelicOnRoomStart(void* player) {
    if (!g_spire.active || !player) return;
    g_spire.roomShield = 0;
    if (g_spire.relics[RL_SHIELD_GEN]) {
        double hm = WorldReal(player, V_HEALTHMAX, 100);
        g_spire.roomShield = hm * 0.25 * g_spire.relics[RL_SHIELD_GEN];
        FxRing(PosX(player), PosY(player), 4, 26, 20, 0xFFE650, 0);
    }
}

void SpireRelicOnRoomClear(void* player) {
    if (!g_spire.active || !player) return;
    const int* r = g_spire.relics;
    if (r[RL_SPRING_DEW] && !r[RL_BLOOD_PACT]) {
        DealHeal(player, player, WorldReal(player, V_HEALTHMAX, 100) * 0.12 * r[RL_SPRING_DEW]);
    }
    if (r[RL_SOUL_DUST]) {
        int mg = NanohaClassId();
        if (mg > 0 && PlayerOwnsClass(mg)) MagicAddCorruptionPct(-12.0 * r[RL_SOUL_DUST]);
        else MagicAddEnergyPct(player, 25.0 * r[RL_SOUL_DUST]);
    }
    if (r[RL_CYCLE_SHARD]) s_cycleShardStacks += r[RL_CYCLE_SHARD];
    if (r[RL_GREED_BOX]) {
        for (int k = 0; k < r[RL_GREED_BOX]; k++) SpireRelicGrant(rand() % 16, 1);
    }
}

void SpireRelicTick(void* player) {
    if (!g_spire.active || !player || g_spire.phase != SP_ARENA_FIGHT) return;
    float px = PosX(player), py = PosY(player);
    if (g_spire.relics[RL_TIME_SPLINTER]) {
        if (++g_spire.timeSplinterTimer >= 600) {
            g_spire.timeSplinterTimer = 0;
            FxRing(px, py, 8, 96, 26, 0xE66EA0, 0);
            void* en[24]; int n = EnemiesNear(px, py, 100.f, en, 24);
            for (int i = 0; i < n; i++) StatusApply(ST_SLOW, en[i], player, 120, 0.55);
        }
    }
    if (g_spire.relics[RL_WALPURGIS_HEART]) {
        if (++g_spire.walpurgisTimer >= 360) {
            g_spire.walpurgisTimer = 0;
            FxRing(px, py, 6, 88, 22, 0x3C28C8, 0);
            void* en[16]; int n = EnemiesNear(px, py, 120.f, en, 16);
            double intel = WorldReal(player, 944, 10);
            for (int i = 0; i < n && i < 6; i++) {
                FxBeam(px, py - 8, PosX(en[i]), PosY(en[i]) - 6, 3.0f, 12, 0x3C28C8, 0);
                DealDamage(player, en[i], intel * 0.9 * g_spire.relics[RL_WALPURGIS_HEART], 0);
            }
        }
    }
}
