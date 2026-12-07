// DredMod Endless Spire: 16 Events (Fantasy + Witch Labyrinth), Campfire 4-choice,
// Shop & Armory (Peddler + vanilla gear rack + relics), and Blacksmith & Enchantment Forge (Upgrade + GivePrefix + Craft).
#include "spire.h"
#include "gml.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <map>
#include <string>

extern void* FindScript(const char* name);
RValue* InstVar(void* inst, int slot);
RValue* GlobalSlot(int slot);
int InstId(void* inst);
void* PlayerInst();
void* FindInstance(int id);
int ForInstances(int id, void (*fn)(void* inst, void* ctx), void* ctx);
double WorldReal(void* inst, int slot, double def);
void DealDamage(void* attacker, void* target, double amount, int type);
void DealHeal(void* healer, void* target, double amount);
void MagicAddCorruptionPct(double pct);
void MagicAddEnergyPct(void* p, double pct);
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
void SfxPlay(const char* name, double gain, double pitch, double vary);

enum {
    G_COINS = 44, G_ITEMS = 78, G_PREFIX = 159,
    V_ATTRPTS = 317, V_EXP = 721, V_HEALTH = 861, V_HEALTHMAX = 862,
    V_ITEMID = 960, V_OWNER = 1180, V_EQUIPPED = 718, OBJ_ITEM = 101
};

// Persistent per-item upgrade levels (+1..+10 -> +15% damage/power per level)
static std::map<int, int> s_itemUpgrades;
static std::vector<int> s_goodPrefixes;
static std::vector<int> s_vanillaGearPool;
struct CashDenom { int itemId; double worth; const char* name; };
static std::vector<CashDenom> s_cashDenoms;

static void EnsureCashDenoms() {
    if (!s_cashDenoms.empty()) return;
    // Verified directly from gml_Script_IsCash & gml_Script_CashInInventory disassembly:
    // Item 3 = x100, Item 2 = x10, Item 1 = x1 (all real vanilla inventory currency items!)
    const int kIds[3] = {3, 2, 1};
    const double kWorth[3] = {100.0, 10.0, 1.0};
    for (int i = 0; i < 3; i++) {
        const char* nm = GGetStr(G_ITEMS, 1, kIds[i]);
        s_cashDenoms.push_back({kIds[i], kWorth[i], (nm && *nm) ? nm : "钱币"});
    }
    Log("SPIRE: vanilla cash denominations ready: %d(%s=100) %d(%s=10) %d(%s=1)",
        s_cashDenoms[0].itemId, s_cashDenoms[0].name,
        s_cashDenoms[1].itemId, s_cashDenoms[1].name,
        s_cashDenoms[2].itemId, s_cashDenoms[2].name);
}

double SpireGetCash() {
    void* p = PlayerInst(); if (!p) return 0;
    static GmlScript cashFn = (GmlScript)FindScript("gml_Script_CashInInventory");
    if (cashFn) {
        RValue a = {}, r = {}; a.kind = VALUE_REAL; a.real = InstId(p);
        RValue* aa[1] = {&a};
        cashFn(p, p, &r, 1, aa);
        double v = ((r.kind & 0xFFFFFF) == VALUE_REAL) ? r.real : 0;
        FreeValue(&r);
        return v;
    }
    RValue* c = GlobalSlot(G_COINS);
    return (c && (c->kind & 0xFFFFFF) == VALUE_REAL) ? c->real : 0;
}

bool SpireSpendCash(double cost) {
    if (cost <= 0) return true;
    void* p = PlayerInst(); if (!p) return false;
    if (SpireGetCash() + 0.001 < cost) return false;
    static GmlScript payFn = (GmlScript)FindScript("gml_Script_PayFromInventory");
    if (payFn) {
        RValue a[2] = {}, r = {};
        a[0].kind = a[1].kind = VALUE_REAL;
        a[0].real = InstId(p); a[1].real = cost;
        RValue* aa[2] = {&a[0], &a[1]};
        payFn(p, p, &r, 2, aa);
        FreeValue(&r);
        return true;
    }
    RValue* c = GlobalSlot(G_COINS);
    if (!c || (c->kind & 0xFFFFFF) != VALUE_REAL || c->real < cost) return false;
    c->real -= cost;
    return true;
}

void SpireAddCash(double amt) {
    if (amt < 1.0) return;
    void* p = PlayerInst(); if (!p) return;
    EnsureCashDenoms();
    static GmlScript add = (GmlScript)FindScript("gml_Script_AddItemIDToInventory");
    if (add && !s_cashDenoms.empty()) {
        int rem = (int)(amt + 0.5);
        int pid = InstId(p);
        for (auto& d : s_cashDenoms) {
            int w = (int)(d.worth + 0.5);
            if (w <= 0 || rem < w) continue;
            int cnt = rem / w;
            if (cnt > 0) {
                RValue a[3] = {}, r = {};
                for (int i = 0; i < 3; i++) a[i].kind = VALUE_REAL;
                a[0].real = pid; a[1].real = d.itemId; a[2].real = cnt;
                RValue* aa[3] = {&a[0], &a[1], &a[2]};
                add(p, p, &r, 3, aa);
                FreeValue(&r);
                rem -= cnt * w;
            }
        }
        return;
    }
    RValue* c = GlobalSlot(G_COINS);
    if (c && (c->kind & 0xFFFFFF) == VALUE_REAL) c->real += amt;
}

void SpireFormatCash(double copper, char* buf, int sz) {
    int c = (int)(copper + 0.5);
    EnsureCashDenoms();
    int d100 = c / 100, d10 = (c % 100) / 10, d1 = c % 10;
    const char* n100 = s_cashDenoms.size() >= 1 ? s_cashDenoms[0].name : "大币";
    const char* n10  = s_cashDenoms.size() >= 2 ? s_cashDenoms[1].name : "银币";
    const char* n1   = s_cashDenoms.size() >= 3 ? s_cashDenoms[2].name : "铜币";
    if (d100 > 0) snprintf(buf, sz, "%d%s %d%s %d%s (%d铜)", d100, n100, d10, n10, d1, n1, c);
    else if (d10 > 0) snprintf(buf, sz, "%d%s %d%s (%d铜)", d10, n10, d1, n1, c);
    else snprintf(buf, sz, "%d %s", c, n1);
}

static double GetCoins() { return SpireGetCash(); }
static bool SpendCoins(double cost) { return SpireSpendCash(cost); }
static void AddCoins(double amt) { SpireAddCash(amt); }

static void GiveVanillaItem(void* p, int itemId) {
    static GmlScript add = (GmlScript)FindScript("gml_Script_AddItemIDToInventory");
    if (!add || !p || itemId <= 0) return;
    RValue a[3] = {}, r = {};
    for (int i = 0; i < 3; i++) a[i].kind = VALUE_REAL;
    a[0].real = InstId(p); a[1].real = itemId; a[2].real = 1;
    RValue* aa[3] = {&a[0], &a[1], &a[2]};
    add(p, p, &r, 3, aa);
    FreeValue(&r);
}

static bool StrContainsCI(const char* hay, const char* needle) {
    if (!hay || !needle || !*needle) return false;
    size_t nl = strlen(needle);
    for (const char* p = hay; *p; p++) {
        size_t i = 0;
        while (i < nl && p[i]) {
            char a = p[i], b = needle[i];
            if (a >= 'A' && a <= 'Z') a += 32;
            if (b >= 'A' && b <= 'Z') b += 32;
            if (a != b) break;
            i++;
        }
        if (i == nl) return true;
    }
    return false;
}

static bool IsGearItem(int id, bool equipped) {
    if (id <= 0) return false;
    const char* nm = GGetStr(G_ITEMS, 1, id);
    const char* key = GGetStr(G_ITEMS, 0, id);
    if (!nm || !*nm || !key || strstr(nm, "Uninitialised") || strstr(key, "Uninitialised")) return false;
    // Always allow exclusive mod weapons (306..310) when owned/equipped
    if (strncmp(key, "DredMod_", 8) == 0) return true;
    // Exclude currency, gems, ores, keys, consumables, crafting mats
    static const char* kBanKey[] = {
        "Coin", "Emerald", "Ruby", "Sapphire", "Diamond", "Gem", "Ore", "Ingot", "Bar",
        "Key", "Potion", "Elixir", "Scroll", "Food", "Meat", "Bread", "Fish", "Fruit", "Apple",
        "Mushroom", "Herb", "Bone", "Skull", "Wood", "Log", "Stone", "Rock", "Coal", "Seed",
        "Dust", "Shard", "Crystal", "Torch", "Bomb", "Blueprint", "Recipe", "Junk", "Scrap",
        "Cloth", "Thread", "Feather", "Skin", "Pelt", "Hide", "Slime", "Gel", "Essence", "Book", "Note"
    };
    static const char* kBanCn[] = {
        "币", "宝石", "矿石", "原矿", "矿", "锭", "钥匙", "药", "膏", "卷轴", "食物", "面包",
        "肉", "鱼", "果", "蘑菇", "骨", "木", "石", "煤", "种子", "碎片", "水晶", "火把",
        "炸弹", "图纸", "配方", "材料", "布料", "羽毛", "皮毛", "凝胶", "精华", "笔记", "箱"
    };
    if (!equipped) {
        for (const char* b : kBanKey) if (StrContainsCI(key, b)) return false;
        for (const char* b : kBanCn) if (strstr(nm, b)) return false;
    }
    if (equipped) return true;
    double spr = GGetReal(G_ITEMS, 18, id, 0);
    if (spr <= 0) return false;
    double reach = GGetReal(G_ITEMS, 113, id, 0);
    double swing = GGetReal(G_ITEMS, 89, id, 0);
    double sc = GGetReal(G_ITEMS, 96, id, 0) + GGetReal(G_ITEMS, 97, id, 0) + GGetReal(G_ITEMS, 98, id, 0) +
                GGetReal(G_ITEMS, 99, id, 0) + GGetReal(G_ITEMS, 100, id, 0) + GGetReal(G_ITEMS, 101, id, 0) + GGetReal(G_ITEMS, 102, id, 0);
    if (reach > 0 || swing > 0 || sc > 0.05) return true;
    // Also allow vanilla armor/helm/boots/robes/rings/amulets matched by equipment keywords
    static const char* kGearKey[] = {
        "Sword", "Blade", "Axe", "Mace", "Hammer", "Dagger", "Knife", "Spear", "Halberd", "Lance",
        "Staff", "Wand", "Rod", "Bow", "Crossbow", "Shield", "Buckler", "Scythe", "Katana", "Rapier",
        "Helm", "Helmet", "Hat", "Hood", "Crown", "Armor", "Armour", "Mail", "Plate", "Robe",
        "Tunic", "Vest", "Cloak", "Cuirass", "Boot", "Greave", "Shoe", "Ring", "Amulet", "Glove", "Gauntlet"
    };
    static const char* kGearCn[] = {
        "剑", "刀", "斧", "锤", "匕", "矛", "戟", "枪", "杖", "弓", "弩", "盾", "镰",
        "盔", "帽", "冠", "甲", "袍", "衣", "披风", "靴", "鞋", "戒", "项链", "护符", "护手", "手套"
    };
    for (const char* g : kGearKey) if (StrContainsCI(key, g)) return true;
    for (const char* g : kGearCn) if (strstr(nm, g)) return true;
    return false;
}

static void EnsurePools() {
    if (s_vanillaGearPool.empty()) {
        for (int id = 1; id < 305; id++) {
            if (IsGearItem(id, false)) s_vanillaGearPool.push_back(id);
        }
        Log("SPIRE: scanned %u vanilla gear items for Shop & Forge", (unsigned)s_vanillaGearPool.size());
    }
    if (s_goodPrefixes.empty()) {
        static const char* kWanted[] = {
            "Masterwork", "Excellent", "Arcane", "Imbued", "Energised", "Seeking",
            "Acute", "Protection", "Sharp", "Reinforced", "Flaming", "Runed", "Gilded", "Strong", "Durable"
        };
        for (int pid = 0; pid < 80; pid++) {
            const char* k = GGetStr(G_PREFIX, 0, pid);
            if (!k || !*k) continue;
            for (const char* w : kWanted) {
                if (strstr(k, w)) { s_goodPrefixes.push_back(pid); break; }
            }
        }
        if (s_goodPrefixes.empty()) {
            // Fallback safe positive indices from InitPrefixQualityData / EnchantmentData
            for (int pid : {0, 1, 14, 16, 17, 19, 20, 21, 22}) s_goodPrefixes.push_back(pid);
        }
        Log("SPIRE: scanned %u positive vanilla prefixes for Enchantment Forge", (unsigned)s_goodPrefixes.size());
    }
}

void SpireItemUpgradeInit() { s_itemUpgrades.clear(); }

double SpireItemBonusMul(void* itemInst) {
    if (!g_spire.active || !itemInst) return 1.0;
    auto it = s_itemUpgrades.find(InstId(itemInst));
    if (it == s_itemUpgrades.end() || it->second <= 0) return 1.0;
    return 1.0 + 0.15 * it->second;
}

static bool ApplyEnchantPrefix(void* p, int itemInstId) {
    EnsurePools();
    static GmlScript gp = (GmlScript)FindScript("gml_Script_GivePrefix");
    if (!gp || !p || itemInstId < 100000 || s_goodPrefixes.empty()) return false;
    int pref = s_goodPrefixes[rand() % s_goodPrefixes.size()];
    RValue a[2] = {}, r = {};
    a[0].kind = a[1].kind = VALUE_REAL;
    a[0].real = itemInstId; a[1].real = pref;
    RValue* aa[2] = {&a[0], &a[1]};
    gp(p, p, &r, 2, aa);
    FreeValue(&r);
    Log("SPIRE: enchanted item inst %d with vanilla prefix %d", itemInstId, pref);
    return true;
}

struct OwnedItem { int instId; int itemId; bool equipped; const char* name; int upg; };
static void ScanPlayerItems(void* p, std::vector<OwnedItem>& out) {
    out.clear();
    if (!p) return;
    struct Ctx { int pid; std::vector<OwnedItem>* out; } ctx = {InstId(p), &out};
    ForInstances(OBJ_ITEM, [](void* ins, void* c) {
        auto* k = (Ctx*)c;
        if ((int)WorldReal(ins, V_OWNER, -1) != k->pid) return;
        int iid = (int)WorldReal(ins, V_ITEMID, -1);
        bool eq = WorldReal(ins, V_EQUIPPED, 0) > 0;
        if (!IsGearItem(iid, eq)) return;
        const char* nm = GGetStr(G_ITEMS, 1, iid);
        int id = InstId(ins);
        k->out->push_back({id, iid, eq, nm ? nm : "装备", s_itemUpgrades[id]});
    }, &ctx);
    // Keep equipped gear at top of the Forge list
    std::vector<OwnedItem> sorted;
    sorted.reserve(out.size());
    for (auto& it : out) if (it.equipped) sorted.push_back(it);
    for (auto& it : out) if (!it.equipped) sorted.push_back(it);
    out.swap(sorted);
}

static bool ButtonRect(double x, double y, double w, double h, const char* label, int borderCol, double mx, double my) {
    bool over = (mx >= x && mx <= x + w && my >= y && my <= y + h);
    DrawAlpha(0.95);
    DrawRect(x, y, x + w, y + h, over ? 0x3A3028 : 0x201B18, false);
    DrawAlpha(1.0);
    DrawRect(x, y, x + w, y + h, over ? 0xFFFFFF : borderCol, true);
    DrawAlign(1, 1);
    DrawText(x + w * 0.5, y + h * 0.5, label, 1.15, over ? 0xFFFFFF : 0xEAEAEA, 1.0);
    if (over && MousePressed(1)) { MouseClear(1); return true; }
    return false;
}

// ============================================================
// 1. 16 MULTI-CHOICE EVENTS (Fantasy Dungeon + Witch Labyrinth)
// ============================================================
struct EventDef {
    const char* title;
    const char* body;
    const char* opt1;
    const char* opt2;
    const char* opt3;
};
static const EventDef kEvents[16] = {
    {"贪婪黄金箱", "一座镶嵌宝石的古老宝箱静静发着微光，锁孔处隐约传出低鸣。", "撬开宝箱（随机得 1 件稀有遗物 + 60 金，但损失 15% 生命）", "小心搜刮周围（安全获得 45 金币）", "转身离开"},
    {"血之祭坛", "暗红石台上刻着古老契约：以鲜血换取力量。", "献祭 25% 生命（获得 1 件史诗遗物 + 嗜血契约）", "献祭 10% 生命（全属性点 +2）", "拒绝祭坛"},
    {"古代锻炉", "无人看守的矮人神炉仍在熊熊燃烧，炉火中浮现符文。", "淬炼身上随机装备（装备强化 +2，免费）", "投入 40 金打造神兵（获得高阶原版装备 + 原生附魔）", "借火休息（回复 30% 生命）"},
    {"镜像试炼", "一面古铜镜映出你满身伤痕的倒影，镜中伸出双剑。", "接受试炼（立即触发 1 次高回报精英战！）", "凝视镜面（获得 150 经验并净化 15% 污浊）", "打碎镜子（获得 50 金）"},
    {"悲叹之种交易", "一名神秘人捧着散发暗紫微光的悲叹之种，低声询问你的愿望。", "接受黑暗馈赠（获得悲叹诅咒 + 1 件史诗遗物）", "交付 50 金净化灵魂（污浊清零 + 回复 40% 生命）", "谢绝交易"},
    {"圆环的低语", "空气中浮现淡粉星光，仿佛遥远的高维意志正注视着你。", "聆听启示（获得「圆环之理碎片」遗物）", "祈求祝福（全回复生命与能量，清零污浊）", "静静告别"},
    {"流浪铁匠", "背着铁砧的矮人老匠人正擦拭战斧，见你走来露齿一笑。", "花 45 金请他为装备附魔（随机 1 件装备加优质前缀 + 强化 +1）", "免费听他指点（获得 +2 自由属性点）", "祝他一路顺风"},
    {"诅咒赌桌", "骷髅荷官洗着骨牌：赢了拿走珍宝，输了留下血肉。", "豪赌一把（60% 赢史诗遗物 + 80 金 / 40% 失 20% 生命）", "小玩一局（75% 赢 65 金 / 25% 失 30 金）", "不碰赌局"},
    {"神秘治愈泉", "清澈见底的碧蓝泉水不断涌出魔力气泡。", "畅饮泉水（生命全满 + 能量全满）", "装满水瓶（获得「晨露圣瓶」遗物）", "投入 20 金许愿（随机获得 1 件普通/稀有遗物）"},
    {"遗忘书库", "高耸的书架上摆满失传魔法书与古老兵法典籍。", "研读奥术典籍（获得 260 经验 + 1 件法系遗物）", "研读剑术古卷（获得 260 经验 + 1 件近战遗物）", "翻找夹层金币（获得 70 金）"},
    {"幽灵商人", "半透明的商人漂浮在黑雾中，摊位上摆着罕见的契约品。", "用 30% 最大生命的当前血量换取 1 件 Boss 核心遗物！", "花 70 金买下神秘包裹（随机 2 件遗物）", "礼貌离开"},
    {"灵魂天平", "一座悬浮在半空的黄金天平，两端分别托着宝石与沙漏。", "选择财富端（立即获得 130 金币）", "选择时间端（获得「迅捷沙漏」遗物 + 1 次免费附魔）", "保持平衡（回复 35% 生命 + 50 金）"},
    {"暗影铁砧", "散发紫黑火焰的魔女铁砧，敲击声如同心跳。", "强化装备并承受反噬（当前装备强化 +2，失 12% 生命）", "拆解铁砧魔晶（获得 1 件稀有遗物）", "远离铁砧"},
    {"星辉祭坛", "穹顶破开一道裂隙，星光笔直洒落在一块残碑上。", "沐浴星光（所有已有遗物中随机 1 件再 +1 层！）", "汲取星力（+3 自由属性点）", "收集星尘（+80 金 + 净化 20% 污浊）"},
    {"失控魔晶", "一块随时可能炸裂的巨型魔力水晶嗡嗡震颤。", "强行吸收（获得「过载线圈」或「魔导永动机」，失 15% 生命）", "稳妥引流（获得 180 经验 + 60 金）", "引爆后撤（无事发生）"},
    {"命运轮盘", "巨大的暗金齿轮缓慢转动，指针指向未知的奖惩。", "转动轮盘！（随机大奖：Boss遗物 / 大量金币 / 免费附魔×2 / 小伤）", "撬下齿轮碎片（获得「破碎怀表」遗物 + 50 金）", "离开房间"},
};

void SpireEventOpen() {
    g_spire.curEventId = rand() % 16;
    g_spire.eventResultTimer = 0;
    g_spire.eventResultText[0] = 0;
    g_spire.phase = SP_EVENT;
}

static void RunEventChoice(int ev, int ch) {
    void* p = PlayerInst(); if (!p) return;
    double hm = WorldReal(p, V_HEALTHMAX, 100);
    auto hurtPct = [&](double pct) {
        RValue* h = InstVar(p, V_HEALTH);
        if (h && (h->kind & 0xFFFFFF) == VALUE_REAL) { h->real -= hm * pct; if (h->real < 1) h->real = 1; }
    };
    auto addAttr = [&](int n) {
        RValue* a = InstVar(p, V_ATTRPTS);
        if (a && (a->kind & 0xFFFFFF) == VALUE_REAL) a->real += n;
    };
    auto addExp = [&](double v) {
        RValue* x = InstVar(p, V_EXP);
        if (x && (x->kind & 0xFFFFFF) == VALUE_REAL) x->real += v;
    };

    if (ch == 2 && (ev == 0 || ev == 1 || ev == 4 || ev == 5 || ev == 6 || ev == 7 || ev == 10 || ev == 12 || ev == 14 || ev == 15)) {
        snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "你稳妥地离开了现场。");
        g_spire.eventResultTimer = 50;
        return;
    }

    switch (ev) {
    case 0:
        if (ch == 0) { hurtPct(0.15); AddCoins(60); SpireRelicGrant(RL_CHAIN_CORE + rand() % 12); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "触发机关受了点伤，但抱走了稀有遗物与 60 金！"); }
        else { AddCoins(45); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "安全搜刮到 45 金币。"); }
        break;
    case 1:
        if (ch == 0) { hurtPct(0.25); SpireRelicGrant(RL_TWIN_GLASS + rand() % 6); SpireRelicGrant(RL_BLOOD_PACT); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "鲜血浸透祭坛！获得史诗遗物与「嗜血契约」！ "); }
        else { hurtPct(0.10); addAttr(2); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "力量涌入体内，自由属性点 +2！"); }
        break;
    case 2: {
        std::vector<OwnedItem> items; ScanPlayerItems(p, items);
        if (ch == 0 && !items.empty()) { s_itemUpgrades[items[0].instId] += 2; snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "神炉将【%s】强化至 +%d！", items[0].name, s_itemUpgrades[items[0].instId]); }
        else if (ch == 1 && SpendCoins(40)) {
            EnsurePools();
            if (!s_vanillaGearPool.empty()) GiveVanillaItem(p, s_vanillaGearPool[rand() % s_vanillaGearPool.size()]);
            snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "打造出一件崭新的高阶装备放入背包！");
        } else { DealHeal(p, p, hm * 0.30); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "温暖的炉火回复了 30%% 生命。"); }
        break;
    }
    case 3:
        if (ch == 0) {
            SpireArenaBuild(p, NT_ELITE, g_spire.biome, g_spire.act, g_spire.totalCleared);
            return;
        } else if (ch == 1) { addExp(150); MagicAddCorruptionPct(-15); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "顿悟获得 150 经验并净化 15%% 污浊。"); }
        else { AddCoins(50); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "从镜框中捡起 50 金币。"); }
        break;
    case 4:
        if (ch == 0) { SpireRelicGrant(RL_GRIEF_CURSE); SpireRelicGrant(RL_TWIN_GLASS + rand() % 6); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "获得「悲叹诅咒」与 1 件史诗遗物！"); }
        else if (SpendCoins(50)) { MagicAddCorruptionPct(-100); DealHeal(p, p, hm * 0.40); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "灵魂重归澄澈，污浊清零并回复 40%% 生命！"); }
        else { snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "金币不足，只好作罢。"); }
        break;
    case 5:
        if (ch == 0) { SpireRelicGrant(RL_CYCLE_SHARD); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "获得史诗遗物「圆环之理碎片」！ "); }
        else { DealHeal(p, p, hm); MagicAddEnergyPct(p, 100); MagicAddCorruptionPct(-100); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "圆环赐福：生命、能量全满，污浊清零！"); }
        break;
    case 6: {
        std::vector<OwnedItem> items; ScanPlayerItems(p, items);
        if (ch == 0 && !items.empty() && SpendCoins(45)) {
            ApplyEnchantPrefix(p, items[0].instId); s_itemUpgrades[items[0].instId]++;
            snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "老匠人为【%s】附魔并强化至 +%d！", items[0].name, s_itemUpgrades[items[0].instId]);
        } else { addAttr(2); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "听完匠人指点，自由属性点 +2！"); }
        break;
    }
    case 7:
        if (ch == 0) {
            if (rand() % 100 < 60) { AddCoins(80); SpireRelicGrant(RL_TWIN_GLASS + rand() % 6); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "大获全胜！赢得 80 金与史诗遗物！"); }
            else { hurtPct(0.20); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "手气不佳，被骷髅划去 20%% 生命..."); }
        } else {
            if (rand() % 100 < 75) { AddCoins(65); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "小赢 65 金币！"); }
            else { SpendCoins(30); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "输掉了 30 金币。"); }
        }
        break;
    case 8:
        if (ch == 0) { DealHeal(p, p, hm); MagicAddEnergyPct(p, 100); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "泉水让你焕然一新，状态全满！"); }
        else if (ch == 1) { SpireRelicGrant(RL_SPRING_DEW); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "获得遗物「晨露圣瓶」！ "); }
        else if (SpendCoins(20)) { SpireRelicGrant(rand() % 28); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "泉底浮出一件遗物！"); }
        else { snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "金币不足 20。"); }
        break;
    case 9:
        if (ch == 0) { addExp(260); SpireRelicGrant(RL_ARCANE_LENS); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "研读魔典：+260 经验与「奥术聚焦镜」！ "); }
        else if (ch == 1) { addExp(260); SpireRelicGrant(RL_WHETSTONE); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "研读剑谱：+260 经验与「锋利磨刀石」！ "); }
        else { AddCoins(70); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "翻出 70 金币。"); }
        break;
    case 10:
        if (ch == 0) { hurtPct(0.30); SpireRelicGrant(RL_GLASS_CANNON + rand() % 5); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "以血换宝，获得 1 件 Boss 核心遗物！"); }
        else if (SpendCoins(70)) { SpireRelicGrant(rand() % 28); SpireRelicGrant(rand() % 28); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "打开包裹获得 2 件遗物！"); }
        else { snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "金币不足 70。"); }
        break;
    case 11:
        if (ch == 0) { AddCoins(130); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "天平倾斜，获得 130 金币！"); }
        else if (ch == 1) { SpireRelicGrant(RL_QUICK_GLASS); g_spire.freeEnchants++; snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "获得「迅捷沙漏」与 1 次免费附魔额度！"); }
        else { DealHeal(p, p, hm * 0.35); AddCoins(50); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "回复 35%% 生命并获得 50 金。"); }
        break;
    case 12: {
        std::vector<OwnedItem> items; ScanPlayerItems(p, items);
        if (ch == 0 && !items.empty()) { hurtPct(0.12); s_itemUpgrades[items[0].instId] += 2; snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "暗影火焰将【%s】强化 +2！", items[0].name); }
        else { SpireRelicGrant(RL_CHAIN_CORE + rand() % 12); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "拆出 1 件稀有遗物！"); }
        break;
    }
    case 13:
        if (ch == 0) {
            std::vector<int> owned; for (int i = 0; i < RL_COUNT; i++) if (g_spire.relics[i] > 0) owned.push_back(i);
            if (!owned.empty()) { int id = owned[rand() % owned.size()]; SpireRelicGrant(id, 1); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "星光共鸣：【%s】再叠 1 层！", SpireRelicName(id)); }
            else { SpireRelicGrant(RL_CYCLE_SHARD); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "星光凝结为「圆环之理碎片」！ "); }
        } else if (ch == 1) { addAttr(3); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "自由属性点 +3！"); }
        else { AddCoins(80); MagicAddCorruptionPct(-20); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "获得 80 金并净化 20%% 污浊。"); }
        break;
    case 14:
        if (ch == 0) { hurtPct(0.15); SpireRelicGrant((rand() % 2) ? RL_OVERLOAD_COIL : RL_ARCANE_ENGINE); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "承受冲击，成功吸收强大遗物！"); }
        else { addExp(180); AddCoins(60); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "稳妥引流：+180 经验、+60 金。"); }
        break;
    case 15:
        if (ch == 0) {
            int r = rand() % 4;
            if (r == 0) { SpireRelicGrant(RL_GLASS_CANNON + rand() % 5); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "头奖！指针停在皇冠，获得 Boss 核心遗物！"); }
            else if (r == 1) { AddCoins(150); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "财运滚滚！获得 150 金币！"); }
            else if (r == 2) { g_spire.freeEnchants += 2; snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "工匠眷顾！获得 2 次免费附魔/强化额度！"); }
            else { hurtPct(0.15); SpireRelicGrant(rand() % 16); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "齿轮划伤了你，但掉出 1 件遗物。"); }
        } else { SpireRelicGrant(RL_BROKEN_WATCH); AddCoins(50); snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "获得「破碎怀表」与 50 金。"); }
        break;
    }
    SfxPlay("spire_relic_pick", 0.85, 1.0, 0.0);
    g_spire.eventResultTimer = 90;
}

void SpireEventDraw(void* self) {
    if (!GmlDrawAvailable() || !InputAvailable()) return;
    double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
    double mx = -1, my = -1; MouseGui(&mx, &my);

    double pw = 660, ph = 370;
    double px0 = vx + (vw - pw) * 0.5, py0 = vy + (vh - ph) * 0.5;
    DrawAlpha(0.84); DrawRect(vx, vy, vx + vw, vy + vh, 0x0C0810, false);
    DrawAlpha(0.96); DrawRect(px0, py0, px0 + pw, py0 + ph, 0x1D1620, false);
    DrawAlpha(1.0); DrawRect(px0, py0, px0 + pw, py0 + ph, 0xD264C8, true);

    const EventDef& ev = kEvents[g_spire.curEventId % 16];
    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(1, 0);
    DrawText(px0 + pw * 0.5, py0 + 20, ev.title, 1.6, 0xD264C8, 1.0);
    DrawText(px0 + pw * 0.5, py0 + 62, ev.body, 1.15, 0xE6E0EA, 1.0);

    if (g_spire.eventResultTimer > 0) {
        DrawText(px0 + pw * 0.5, py0 + 150, g_spire.eventResultText, 1.3, 0x46D7FF, 1.0);
        if (ButtonRect(px0 + pw * 0.5 - 100, py0 + ph - 66, 200, 40, "继续前进", 0x46D7FF, mx, my)) {
            g_spire.eventResultTimer = 0;
            SpireFinishNode();
        }
    } else {
        if (ButtonRect(px0 + 40, py0 + 125, pw - 80, 48, ev.opt1, 0x46D7FF, mx, my)) RunEventChoice(g_spire.curEventId, 0);
        if (ButtonRect(px0 + 40, py0 + 188, pw - 80, 48, ev.opt2, 0xFFE650, mx, my)) RunEventChoice(g_spire.curEventId, 1);
        if (ButtonRect(px0 + 40, py0 + 251, pw - 80, 48, ev.opt3, 0x888888, mx, my)) RunEventChoice(g_spire.curEventId, 2);
    }
    DrawAlign(0, 0); (void)self;
}

// ============================================================
// 2. CAMPFIRE (4 choices)
// ============================================================
void SpireCampfireOpen() {
    g_spire.campfireDone = false;
    g_spire.eventResultText[0] = 0;
    g_spire.phase = SP_CAMPFIRE;
}

void SpireCampfireDraw(void* self) {
    if (!GmlDrawAvailable() || !InputAvailable()) return;
    double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
    double mx = -1, my = -1; MouseGui(&mx, &my);
    void* p = PlayerInst();

    double pw = 640, ph = 390;
    double px0 = vx + (vw - pw) * 0.5, py0 = vy + (vh - ph) * 0.5;
    DrawAlpha(0.84); DrawRect(vx, vy, vx + vw, vy + vh, 0x0E0A08, false);
    DrawAlpha(0.96); DrawRect(px0, py0, px0 + pw, py0 + ph, 0x201812, false);
    DrawAlpha(1.0); DrawRect(px0, py0, px0 + pw, py0 + ph, 0x3C96FF, true);

    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(1, 0);
    DrawText(px0 + pw * 0.5, py0 + 20, "营火休整 · 选择 1 项整备行动", 1.55, 0x3C96FF, 1.0);

    if (g_spire.campfireDone) {
        DrawText(px0 + pw * 0.5, py0 + 160, g_spire.eventResultText, 1.3, 0x64FF8C, 1.0);
        if (ButtonRect(px0 + pw * 0.5 - 100, py0 + ph - 66, 200, 40, "离开营火", 0x46D7FF, mx, my)) SpireFinishNode();
        DrawAlign(0, 0); return;
    }

    if (ButtonRect(px0 + 40, py0 + 82, pw - 80, 52, "【休息】回复 50% 最大生命并清零污浊度", 0x64FF8C, mx, my) && p) {
        DealHeal(p, p, WorldReal(p, V_HEALTHMAX, 100) * 0.50);
        MagicAddCorruptionPct(-100);
        snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "在温暖篝火旁休整完毕，状态大幅恢复！");
        g_spire.campfireDone = true;
    }
    if (ButtonRect(px0 + 40, py0 + 148, pw - 80, 52, "【快捷淬炼】免费强化当前装备 +1 并附魔优质前缀", 0xFFAA46, mx, my) && p) {
        std::vector<OwnedItem> items; ScanPlayerItems(p, items);
        if (!items.empty()) {
            int pick = 0; for (size_t i = 0; i < items.size(); i++) if (items[i].equipped) { pick = (int)i; break; }
            s_itemUpgrades[items[pick].instId]++;
            ApplyEnchantPrefix(p, items[pick].instId);
            snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "【%s】淬炼成功，强化至 +%d 并注入附魔！", items[pick].name, s_itemUpgrades[items[pick].instId]);
        } else {
            g_spire.freeEnchants++;
            snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "暂无可淬炼装备，已转化为 1 次免费工坊附魔额度！");
        }
        SfxPlay("spire_enchant", 0.9, 1.0, 0.0);
        g_spire.campfireDone = true;
    }
    if (ButtonRect(px0 + 40, py0 + 214, pw - 80, 52, "【属性特训】立即获得 +2 自由属性点", 0x46D7FF, mx, my) && p) {
        RValue* a = InstVar(p, V_ATTRPTS); if (a && (a->kind & 0xFFFFFF) == VALUE_REAL) a->real += 2;
        snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "特训完成！自由属性点 +2。");
        g_spire.campfireDone = true;
    }
    if (ButtonRect(px0 + 40, py0 + 280, pw - 80, 52, "【冥想顿悟】随机使 1 件已有遗物再叠 +1 层并 +180 经验", 0xD264C8, mx, my) && p) {
        RValue* x = InstVar(p, V_EXP); if (x && (x->kind & 0xFFFFFF) == VALUE_REAL) x->real += 180;
        std::vector<int> owned; for (int i = 0; i < RL_COUNT; i++) if (g_spire.relics[i] > 0) owned.push_back(i);
        if (!owned.empty()) {
            int id = owned[rand() % owned.size()]; SpireRelicGrant(id, 1);
            snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "冥想顿悟：【%s】强化为 x%d，并获得 180 经验！", SpireRelicName(id), g_spire.relics[id]);
        } else {
            SpireRelicGrant(rand() % 16, 1);
            snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "冥想感悟到 1 件新遗物并获得 180 经验！");
        }
        g_spire.campfireDone = true;
    }
    DrawAlign(0, 0); (void)self;
}

// ============================================================
// 3. SHOP & ARMORY (Vanilla Gear Rack + Relics + Services)
// ============================================================
static void RollShopStock() {
    EnsurePools();
    double priceMul = g_spire.relics[RL_GREED_BOX] > 0 ? 1.8 : 1.0;
    for (int i = 0; i < 3; i++) {
        int id = (i == 2) ? (RL_CHAIN_CORE + rand() % 18) : (rand() % 28);
        g_spire.shopRelics[i] = id;
        int rar = SpireRelicRarity(id);
        g_spire.shopRelicCost[i] = (int)((rar == 2 ? 120 : (rar == 1 ? 80 : 50)) * priceMul);
        g_spire.shopRelicBought[i] = false;
    }
    for (int i = 0; i < 4; i++) {
        int iid = s_vanillaGearPool.empty() ? 1 : s_vanillaGearPool[rand() % s_vanillaGearPool.size()];
        g_spire.shopGearIds[i] = iid;
        double baseW = GGetReal(G_ITEMS, 11, iid, 30);
        int cost = (int)((35 + baseW * 0.4 + g_spire.act * 10) * priceMul);
        if (cost < 30) cost = 30; if (cost > 180) cost = 180;
        g_spire.shopGearCost[i] = cost;
        g_spire.shopGearBought[i] = false;
    }
}

void SpireShopOpen() {
    g_spire.shopRerollCost = 30;
    RollShopStock();
    g_spire.phase = SP_SHOP;
}

void SpireShopDraw(void* self) {
    if (!GmlDrawAvailable() || !InputAvailable()) return;
    double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
    double mx = -1, my = -1; MouseGui(&mx, &my);
    void* p = PlayerInst();

    double pw = 860, ph = 520;
    double px0 = vx + (vw - pw) * 0.5, py0 = vy + (vh - ph) * 0.5;
    DrawAlpha(0.84); DrawRect(vx, vy, vx + vw, vy + vh, 0x0C0A08, false);
    DrawAlpha(0.96); DrawRect(px0, py0, px0 + pw, py0 + ph, 0x1D1914, false);
    DrawAlpha(1.0); DrawRect(px0, py0, px0 + pw, py0 + ph, 0x46D7FF, true);

    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(1, 0);
    char cashBuf[64]; SpireFormatCash(GetCoins(), cashBuf, sizeof cashBuf);
    char hdr[160]; snprintf(hdr, sizeof hdr, "旅商与军械房  |  背包钱币: %s  (同步原版货币)", cashBuf);
    DrawText(px0 + pw * 0.5, py0 + 16, hdr, 1.4, 0x46D7FF, 1.0);

    // Row 1: 4 Vanilla Equipment items
    DrawAlign(0, 0);
    DrawText(px0 + 28, py0 + 54, "原版装备货架（直接购买入包）：", 1.15, 0xFFE650, 1.0);
    for (int i = 0; i < 4; i++) {
        double x = px0 + 28 + i * 204, y = py0 + 82, w = 192, h = 110;
        int iid = g_spire.shopGearIds[i];
        const char* nm = GGetStr(G_ITEMS, 1, iid); if (!nm) nm = "原版装备";
        bool bought = g_spire.shopGearBought[i];
        bool over = !bought && (mx >= x && mx <= x + w && my >= y && my <= y + h);
        DrawRect(x, y, x + w, y + h, bought ? 0x161412 : (over ? 0x362E22 : 0x221E18), false);
        DrawRect(x, y, x + w, y + h, bought ? 0x444444 : (over ? 0xFFFFFF : 0xFFE650), true);
        DrawAlign(1, 0);
        DrawText(x + w * 0.5, y + 16, nm, 1.15, bought ? 0x666666 : 0xFFFFFF, 1.0);
        char pr[32]; snprintf(pr, sizeof pr, bought ? "已售罄" : "%d 铜币", g_spire.shopGearCost[i]);
        DrawText(x + w * 0.5, y + 66, pr, 1.15, bought ? 0x666666 : 0x46D7FF, 1.0);
        if (over && MousePressed(1) && p) {
            MouseClear(1);
            if (SpendCoins(g_spire.shopGearCost[i])) {
                GiveVanillaItem(p, iid);
                g_spire.shopGearBought[i] = true;
                SfxPlay("spire_relic_pick", 0.8, 1.1, 0.0);
            }
        }
    }

    // Row 2: 3 Mod Relics
    DrawAlign(0, 0);
    DrawText(px0 + 28, py0 + 210, "模组遗物展台：", 1.15, 0xDC64FF, 1.0);
    for (int i = 0; i < 3; i++) {
        double x = px0 + 28 + i * 272, y = py0 + 238, w = 260, h = 128;
        int rid = g_spire.shopRelics[i];
        bool bought = g_spire.shopRelicBought[i];
        bool over = !bought && (mx >= x && mx <= x + w && my >= y && my <= y + h);
        DrawRect(x, y, x + w, y + h, bought ? 0x161412 : (over ? 0x382838 : 0x221A24), false);
        DrawRect(x, y, x + w, y + h, bought ? 0x444444 : (over ? 0xFFFFFF : 0xDC64FF), true);
        DrawAlign(1, 0);
        DrawText(x + w * 0.5, y + 12, SpireRelicName(rid), 1.2, bought ? 0x666666 : 0xFFFFFF, 1.0);
        DrawText(x + w * 0.5, y + 44, SpireRelicDesc(rid), 0.95, bought ? 0x555555 : 0xCCCCCC, 1.0);
        char pr[32]; snprintf(pr, sizeof pr, bought ? "已购买" : "%d 铜币", g_spire.shopRelicCost[i]);
        DrawText(x + w * 0.5, y + 92, pr, 1.15, bought ? 0x666666 : 0x46D7FF, 1.0);
        if (over && MousePressed(1)) {
            MouseClear(1);
            if (SpendCoins(g_spire.shopRelicCost[i])) {
                SpireRelicGrant(rid, 1);
                g_spire.shopRelicBought[i] = true;
                SfxPlay("spire_relic_pick", 0.9, 1.0, 0.0);
            }
        }
    }

    // Row 3: Services + Close
    char rb[48]; snprintf(rb, sizeof rb, "刷新货架 (%d 铜)", g_spire.shopRerollCost);
    if (ButtonRect(px0 + 28, py0 + 392, 185, 42, rb, 0xFFE650, mx, my)) {
        if (SpendCoins(g_spire.shopRerollCost)) { g_spire.shopRerollCost += 15; RollShopStock(); }
    }
    if (ButtonRect(px0 + 228, py0 + 392, 195, 42, "净化污浊+回血 (40铜)", 0x64FF8C, mx, my) && p) {
        if (SpendCoins(40)) { MagicAddCorruptionPct(-100); DealHeal(p, p, WorldReal(p, V_HEALTHMAX, 100) * 0.4); }
    }
    if (ButtonRect(px0 + 438, py0 + 392, 185, 42, "购买 +1 属性点 (55铜)", 0x46D7FF, mx, my) && p) {
        if (SpendCoins(55)) { RValue* a = InstVar(p, V_ATTRPTS); if (a && (a->kind & 0xFFFFFF) == VALUE_REAL) a->real += 1; }
    }
    if (ButtonRect(px0 + 648, py0 + 392, 184, 42, "关闭面板 (可找旅商)", 0xAAAAAA, mx, my)) {
        g_spire.phase = SP_ARENA_CLEAR;
    }
    if (ButtonRect(px0 + pw * 0.5 - 110, py0 + ph - 52, 220, 38, "离开商店 · 打开路线图", 0x46D7FF, mx, my)) {
        SpireFinishNode();
    }
    DrawAlign(0, 0); (void)self;
}

// ============================================================
// 4. BLACKSMITH & ENCHANTMENT FORGE (Upgrade + GivePrefix + Craft)
// ============================================================
void SpireForgeOpen() {
    EnsurePools();
    g_spire.forgeSelectedIdx = 0;
    g_spire.forgeCraftReady = false;
    g_spire.eventResultText[0] = 0;
    g_spire.phase = SP_FORGE;
}

void SpireForgeDraw(void* self) {
    if (!GmlDrawAvailable() || !InputAvailable()) return;
    double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
    double mx = -1, my = -1; MouseGui(&mx, &my);
    void* p = PlayerInst();

    double pw = 860, ph = 530;
    double px0 = vx + (vw - pw) * 0.5, py0 = vy + (vh - ph) * 0.5;
    DrawAlpha(0.84); DrawRect(vx, vy, vx + vw, vy + vh, 0x0A0C10, false);
    DrawAlpha(0.96); DrawRect(px0, py0, px0 + pw, py0 + ph, 0x181B22, false);
    DrawAlpha(1.0); DrawRect(px0, py0, px0 + pw, py0 + ph, 0xFFAA46, true);

    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(1, 0);
    char cashBuf[64]; SpireFormatCash(GetCoins(), cashBuf, sizeof cashBuf);
    char hdr[192];
    snprintf(hdr, sizeof hdr, "铁匠与附魔工坊  |  背包钱币: %s  |  免费附魔额度: %d", cashBuf, g_spire.freeEnchants);
    DrawText(px0 + pw * 0.5, py0 + 16, hdr, 1.4, 0xFFAA46, 1.0);

    std::vector<OwnedItem> items;
    ScanPlayerItems(p, items);
    if (g_spire.forgeSelectedIdx >= (int)items.size()) g_spire.forgeSelectedIdx = items.empty() ? -1 : 0;

    // Left column: player's items
    DrawAlign(0, 0);
    DrawText(px0 + 26, py0 + 54, "选择要升级 / 附魔的装备：", 1.15, 0xFFE650, 1.0);
    int maxShow = (int)items.size() > 9 ? 9 : (int)items.size();
    for (int i = 0; i < maxShow; i++) {
        double y = py0 + 82 + i * 38;
        bool sel = (i == g_spire.forgeSelectedIdx);
        char lb[96];
        snprintf(lb, sizeof lb, "%s%s (+%d)", items[i].equipped ? "（装备中）" : "", items[i].name, items[i].upg);
        if (ButtonRect(px0 + 26, y, 360, 32, lb, sel ? 0x64FF8C : 0x666666, mx, my)) {
            g_spire.forgeSelectedIdx = i;
        }
    }
    if (items.empty()) DrawText(px0 + 36, py0 + 100, "背包与身上暂无可强化装备", 1.1, 0x888888, 1.0);

    // Right column: Upgrade / GivePrefix Enchant / Craft 3-pick-1
    double rx = px0 + 414, rw = 418;
    if (g_spire.forgeSelectedIdx >= 0 && g_spire.forgeSelectedIdx < (int)items.size()) {
        OwnedItem& it = items[g_spire.forgeSelectedIdx];
        int upgCost = g_spire.freeEnchants > 0 ? 0 : (35 + it.upg * 20);
        int enchCost = g_spire.freeEnchants > 0 ? 0 : 45;
        char b1[96], b2[96];
        snprintf(b1, sizeof b1, "强化 %s 至 +%d (+15%%威力) (%s)", it.name, it.upg + 1,
            upgCost == 0 ? "免费!" : (std::to_string(upgCost) + "铜").c_str());
        snprintf(b2, sizeof b2, "附魔 %s 注入优质前缀 (%s)", it.name,
            enchCost == 0 ? "免费!" : "45铜");

        if (ButtonRect(rx, py0 + 82, rw, 52, b1, 0x64FF8C, mx, my)) {
            bool ok = (upgCost == 0) ? (g_spire.freeEnchants--, true) : SpendCoins(upgCost);
            if (ok) {
                s_itemUpgrades[it.instId]++;
                snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "强化成功！【%s】已升至 +%d（威力 x%.2f）", it.name, s_itemUpgrades[it.instId], 1.0 + 0.15 * s_itemUpgrades[it.instId]);
                SfxPlay("spire_enchant", 0.9, 1.05, 0.0);
            } else snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "金币不足！");
        }
        if (ButtonRect(rx, py0 + 148, rw, 52, b2, 0xD264FF, mx, my)) {
            bool ok = (enchCost == 0) ? (g_spire.freeEnchants--, true) : SpendCoins(enchCost);
            if (ok && ApplyEnchantPrefix(p, it.instId)) {
                snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "附魔成功！已为【%s】注入原版高品质前缀！", it.name);
                SfxPlay("spire_enchant", 0.9, 1.2, 0.0);
            } else snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "金币不足或附魔不可用！");
        }
    }

    // Craft 3-pick-1 vanilla gear section
    DrawAlign(0, 0);
    DrawText(rx, py0 + 220, "定向锻造高阶原版装备：", 1.15, 0x46D7FF, 1.0);
    if (!g_spire.forgeCraftReady) {
        if (ButtonRect(rx, py0 + 250, rw, 48, "花费 50 铜锻造 3 件装备并任选 1 件", 0x46D7FF, mx, my)) {
            if (SpendCoins(50) && !s_vanillaGearPool.empty()) {
                for (int k = 0; k < 3; k++) g_spire.forgeCraftIds[k] = s_vanillaGearPool[rand() % s_vanillaGearPool.size()];
                g_spire.forgeCraftReady = true;
                SfxPlay("spire_enchant", 0.85, 0.95, 0.0);
            } else snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "钱币不足 50 铜！");
        }
    } else {
        for (int k = 0; k < 3; k++) {
            const char* nm = GGetStr(G_ITEMS, 1, g_spire.forgeCraftIds[k]);
            char cb[64]; snprintf(cb, sizeof cb, "领取：%s", nm ? nm : "装备");
            if (ButtonRect(rx, py0 + 248 + k * 42, rw, 36, cb, 0xFFE650, mx, my) && p) {
                GiveVanillaItem(p, g_spire.forgeCraftIds[k]);
                snprintf(g_spire.eventResultText, sizeof g_spire.eventResultText, "已将【%s】收入背包！", nm ? nm : "装备");
                g_spire.forgeCraftReady = false;
                SfxPlay("spire_relic_pick", 0.9, 1.0, 0.0);
            }
        }
    }

    if (g_spire.eventResultText[0]) {
        DrawAlign(1, 0);
        DrawText(px0 + pw * 0.5, py0 + ph - 94, g_spire.eventResultText, 1.15, 0x64FF8C, 1.0);
    }
    if (ButtonRect(px0 + pw * 0.5 - 115, py0 + ph - 52, 230, 38, "离开工坊 · 打开路线图", 0xFFAA46, mx, my)) {
        SpireFinishNode();
    }
    DrawAlign(0, 0); (void)self;
}
