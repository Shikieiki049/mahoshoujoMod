// DredMod: the four exclusive weapons (design v2, chapter 3).
//   items 306..309 appended to the game's item table: the item loops are capped by one shared constant (-306.0),
//   every loop that reads it is redirected to our own -310.0 (all sites checked first, all-or-nothing);
//   each weapon is a copy of a vanilla template row (staff / bow / shield / axe) with our names and sprites;
//   the first magical-girl branch learned gives its weapon (once per run), a lost weapon comes back on the next floor;
//   forms follow the classes learned (the item row itself changes: sprite, names, reach);
//   effects work while the weapon is held (seen in the player's Wield_* calls) through the mod's own hooks.
#include "gml.h"
#include "status.h"
#include "MinHook.h"
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <map>

RValue* InstVar(void* inst, int slot); int InstId(void* inst); void* PlayerInst(); void* WorldInst(int id);
void* FindInstance(int id); int ForInstances(int id, void (*fn)(void* inst, void* ctx), void* ctx);
float PosX(void* inst); float PosY(void* inst); bool IsEnemy(void* inst); bool Alive(void* inst);
int NanohaSprite(const char* n); bool ModClassActive(int id); int PlayerClassSlotRank(int id, int slot); int CompanionOf(int mainCls);
void DealDamage(void* attacker, void* target, double amount, int type); void DealHeal(void* healer, void* target, double amount);
double MagicSpellPowerMul(void* p);
bool MousePressed(int btn); bool MouseDown(int btn); bool MouseGui(double* x, double* y); double GuiWidth();
void FxRing(float x, float y, float r0, float r1, int dur, int col, int delay);
void FxGlow(float x, float y, float radius, int dur, int col, int delay);
void FxSprite(int spr, float x, float y, float xs, float ys, float rot, int dur, bool top);
void FxBeam(float x0, float y0, float x1, float y1, float width, int dur, int col, int delay);
void FxSparks(float x, float y, int n, float speed, int dur, int col, int delay, float grav);
void FxPart(int kind, float x, float y, float vx, float vy, int dur, float scale, int col, int delay, float grav);
void FxCircleAt(int fam, float x, float y, float scale, int dur, int col, bool top, int delay); int FxFamilyOf(const char* n);
void SfxPlay(const char* name, double gain, double pitch, double vary);
bool KitToggleOn(int ab);
void MgWeaponBolt(void* c, double dmg); void MgWeaponThrust(void* c, double dmg); void MgWeaponPistol(void* c, double dmg);
void MgWeaponSplit(void* c, void* from, double dmg); void MgWeaponCut(void* c, double dmg); void MgWeaponLightning(void* c, void* t, double dmg); void MgWeaponSlash(void* c, double dmg);
void MgWeaponCrossSlash(void* c, double dmg, bool envoy); void MgWeaponWheelCut(void* c, double dmg);
void MagicAddCorruptionPct(double pct); void KitOnMeleeSwing(void* p);

enum { OBJ_ARROW = 131, V_CASTER = 447, V_ENERGY = 698, V_ENERGYMAX = 705, V_HEALTHMAX = 862 };
enum { V_ENG = 710, V_STR = 1528, V_DEX = 624, V_SPD = 1446 };
enum { V_INT = 944, V_ITEMID = 960, V_CLASSES = 485, V_OWNER = 1180, G_ITEMS = 78, G_IDENT = 73, G_PAUSED = 151, G_FLOOR = 65, OBJ_ITEM = 101 };
enum { C_NANOHA = 112, C_MADOKA = 113, C_HOMURA = 108, C_FATE = 109, C_EXCEED = 114, C_ULTMADOKA = 115, C_DEVILHOMURA = 116,
       C_KRIEMHILD = 117, C_HOMULILLY = 118, C_SONIC = 119, C_SAYAKA = 132, C_OKTAVIA = 133, C_ENVOYSAYAKA = 134 };
enum { PK_STAR, PK_PETAL, PK_FEATHER, PK_BOLT, PK_SHARD };
enum : int { K_PINK = 0xC878FF, K_GOLD = 0x46D7FF, K_BLUE = 0xFFC864, K_HOMURA = 0xE66EA0, K_WHITE = 0xFFFFFF, K_DARK = 0x8C3C78, K_RED = 0x3C28C8, K_AQUA = 0xFFE664 };
enum { W_RH, W_BOW, W_SHIELD, W_BARD, W_CUTLASS, W_N };
static const int ITEM0 = 306;
static const float TILE = 16.f;

// ---- the definitions ----
struct Form { const char* spr; const char* cn; const char* en; const char* fx; int tmpl; double reach; };
struct WDef { int cls; int tmpl; const char* key; const char* desc; Form f[3]; };
static const WDef kW[W_N] = {
    {C_NANOHA, 184, "DredMod_RaisingHeart", "智能型装置, 红色宝珠会回应主人的意志",
     {{"wpn_rh_device", "旭日之心", "Raising Heart", "追踪魔法弹每发最多消耗 10% 能量#普攻追加一枚粉色魔力弹 (50% 伤害)#神圣射击 +1 轮, 施法能量 -10%", 184, 0},
      {"wpn_rh_shooting", "旭日之心 射击模式", "Raising Heart: Shooting", "追踪魔法弹每发最多消耗 10% 能量#普攻追加一枚粉色魔力弹 (50% 伤害)#神圣射击 +1 轮, 施法能量 -10%#神圣砲击伤害 +15%", 184, 0},
      {"wpn_rh_excelion", "旭日之心 Exelion", "Raising Heart: Exelion", "追踪魔法弹每发最多消耗 10% 能量#普攻追加突刺与魔力爆发 (90% 伤害)#神圣射击 +1 轮, 施法能量 -10%#神圣砲击 +15%, Excellion 冷却 -25%", 184, 0}}},
    {C_MADOKA, 154, "DredMod_RoseBow", "玫瑰缠绕的长弓, 射出的光箭会开出小花",
     {{"wpn_bow_rose", "玫瑰之弓", "Rose Bow", "普攻命中开出小花#光之箭 +1 轮, 治疗量 +10%", 154, 0},
      {"wpn_bow_goddess", "女神之弓", "Bow of the Goddess", "普攻命中分裂出 3 支小箭#光之箭 +1 轮, 治疗量 +10%#救赎之箭冷却 -20%", 154, 0},
      {"wpn_bow_dark", "救济之弓", "Bow of Salvation", "普攻命中吸取 2% 伤害为生命#光之箭 +1 轮, 治疗量 +10%", 154, 0}}},
    {C_HOMURA, 146, "DredMod_TimeShield", "藏着沙漏与武器库的小圆盾",
     {{"wpn_sh_base", "时之盾", "Shield of Time", "攻击时用盾中的手枪射击, 每发 45% (75%ENG+25%INT) 伤害#时间停止 +1 秒, 时停中普攻伤害 +50%", 146, 0},
      {"wpn_sh_dark", "黑暗之魂珠", "Dark Soul Gem", "攻击时用盾中的手枪射击, 每发 45% (75%ENG+25%INT) 伤害#时间停止 +1 秒, 时停中普攻伤害 +50%#时停结束时追加 50% 累积伤害", 146, 0},
      {"wpn_sh_reel", "记忆的放映机", "Projector of Memories", "攻击时用盾中的手枪射击, 每发 45% (75%ENG+25%INT) 伤害#时间停止 +1 秒, 时停中普攻伤害 +50%#断头铁轨 +1 条, 胶片回放 +10%", 146, 0}}},
    {C_FATE, 133, "DredMod_Bardiche", "闪耀金光的智能型装置, 可变形为镰与剑",
     {{"wpn_bd_axe", "雷光战斧 镰刀形态", "Bardiche: Haken", "镰刀形态: 雷光加持法术#法术伤害 +20%, 普攻伤害 -10%#普攻命中附带 40% 雷击并回复 2% 能量#光子长枪 +1 发#按形态键切换: 镰刀 / 双剑 / 大剑", 145, 23},
      {"wpn_bd_scythe", "雷光战斧 双剑形态", "Bardiche: Riot Zamber", "双剑形态: 两把光刃轮流挥砍#攻击更快, 副手剑追加一次斩击 (35%)#普攻附带 20% 雷击#光子长枪 +1 发#按形态键切换: 镰刀 / 双剑 / 大剑", 133, 22},
      {"wpn_bd_zamber", "雷光战斧 斩舰刀", "Bardiche: Zamber", "大剑形态: 沉重的一击#普攻伤害 +40%, 挥动更慢#每次攻击大范围横斩 (60%)#等离子斩舰刀 +15%, 法术伤害 -10%#光子长枪 +1 发#按形态键切换: 镰刀 / 双剑 / 大剑", 145, 30}}},
    {C_SAYAKA, 133, "DredMod_Cutlass", "护手如浪花的西洋军刀, 回应治愈与守护的祈愿",
     {{"wpn_cutlass_base", "西洋军刀", "Cutlass", "单手高速剑: 每第 3 次普攻挥出十字剑气并回 2% 生命#急板连斩 +1 道斩击", 133, 21},
      {"wpn_cutlass_envoy", "圆环圣剑", "Blade of the Cycles", "单手高速剑: 每第 2 次普攻挥出神圣剑气、回 2% 生命并净化 0.5% 污浊#急板连斩 +1 道, 潮汐十字斩冷却 -20%", 133, 23},
      {"wpn_cutlass_wheel", "命运车轮剑", "Wheel Sword of Fate", "单手骑士剑: 每次普攻附带命运车轮切割并吸取 2% 伤害为生命#急板连斩 +1 道, 命运之轮冷却 -20%", 133, 26}}},
};

// ---- state ----
static bool s_items;          // the five rows exist
static int s_granted = -1;    // the weapon given this run (W_*), -1 none yet
static int s_form[W_N] = {-1, -1, -1, -1, -1};
static int s_seen[W_N] = {-1000, -1000, -1000, -1000, -1000};
static int s_frame, s_lastFloor = -1, s_cd, s_cutCount;
static int s_bdForm;
static int s_offSwing = -1;   // Riot Zamber: frame the off-hand blade swings   // Bardiche: 0 Haken, 1 Riot Zamber, 2 Zamber (the form key cycles)
static float s_offAng = 0;    // Riot Zamber: aim angle (rad) captured when the off-hand swing begins
static std::map<int, double> s_stopDmg;   // Dark Soul Gem: damage taken while time-stopped, per target

static double Real(void* p, int s, double d = 0) { RValue* v = p ? InstVar(p, s) : nullptr; return v && (v->kind & 0xFFFFFF) == VALUE_REAL ? v->real : d; }
static double Int(void* p) { return Real(p, V_INT, 5) * MagicSpellPowerMul(p); }
// the weapons' power: 75% ENG + 25% INT (Bardiche: +15% each of STR / DEX / SPD), like their item scaling
static double Pow(void* p, int w) {
    double v = 0.75 * Real(p, V_ENG, 5) + 0.25 * Real(p, V_INT, 5);
    if (w == W_BARD || w == W_CUTLASS) v += 0.15 * (Real(p, V_STR, 5) + Real(p, V_DEX, 5) + Real(p, V_SPD, 5));
    return v * MagicSpellPowerMul(p);
}
static int Floor() { RValue* f = GlobalSlot(G_FLOOR); return f && (f->kind & 0xFFFFFF) == VALUE_REAL ? (int)f->real : -1; }
static bool s_equip[W_N];   // our item instance is equipped by the player (item var 718), scanned every 10 frames
static float Rnd01() { return rand() / (float)RAND_MAX; }
static bool Held(int w) { return s_items && (s_frame - s_seen[w] <= 3 || s_equip[w]); }
bool WpnHasCutlass() { return Held(W_CUTLASS); }
static int WeaponOfItem(int itemId) { int w = itemId - ITEM0; return s_items && w >= 0 && w < W_N ? w : -1; }

// ---- the item-count cap ----
static double s_cap = -311.0;
static bool PatchCap() {
    static const unsigned kSites[] = {0x5da416, 0x5deca6, 0x8b497a, 0x952ced, 0x9c2e57, 0x9c390a, 0xcee903};
    const unsigned oldVa = 0x11a2c90;
    unsigned want = (unsigned)(g_base + (oldVa - 0x400000));
    if (*(double*)want != -306.0) { Log("WPN: item cap constant is not -306 -> weapons disabled"); return false; }
    for (unsigned s : kSites) {
        unsigned char* p = (unsigned char*)(g_base + (s - 0x400000)); unsigned cur; memcpy(&cur, p, 4);
        if (p[-4] != 0xf2 || p[-3] != 0x0f || p[-2] != 0x58 || (p[-1] & 0xC7) != 0x05 || cur != want) {
            Log("WPN: item cap site %08x unexpected -> weapons disabled", s); return false; }
    }
    for (unsigned s : kSites) {
        unsigned char* p = (unsigned char*)(g_base + (s - 0x400000)); DWORD old;
        VirtualProtect(p, 4, PAGE_EXECUTE_READWRITE, &old); unsigned nv = (unsigned)(uintptr_t)&s_cap; memcpy(p, &nv, 4); VirtualProtect(p, 4, old, &old);
    }
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    return true;
}

// ---- the item rows ----
static int ItemRows() { RValue* v = GlobalSlot(G_ITEMS); return v && (v->kind & 0xFFFFFF) == VALUE_ARRAY && v->arr ? v->arr->numRows : 0; }
static void CopyItem(int src, int dst, bool keepText) {
    int rows = ItemRows();
    for (int f = 0; f < rows; f++) {
        if (keepText && (f <= 7 || f == 32)) continue;
        const RValue* v = GGet(G_ITEMS, f, src); if (!v) continue;
        int k = v->kind & 0xFFFFFF; if (k == VALUE_ARRAY || k == VALUE_PTR) continue;
        RValue tmp = *v; if (RValue* d = GArr(G_ITEMS, f, dst)) CopyValue(d, &tmp);
    }
}
static void SetText(int id, int f, const char* s) { const char* cur = GGetStr(G_ITEMS, f, id); if (!cur || strcmp(cur, s)) GSetStr(G_ITEMS, f, id, s); }
static double Growth(int w);
static void ApplyForm(int w, int form, bool full) {
    const WDef& d = kW[w]; const Form& f = d.f[form]; int id = ITEM0 + w;
    if (full) CopyItem(f.tmpl, id, false);
    SetText(id, 0, d.key); SetText(id, 1, f.cn); SetText(id, 2, f.cn); SetText(id, 32, f.en);
    const char* desc = d.desc;
    if (w == W_BOW) desc = form == 1 ? "圆环之理赐福的神圣之弓, 光箭命中会分裂星光" : form == 2 ? "沾染悲叹的漆黑长弓, 暗紫魔箭命中会汲取生命" : d.desc;
    if (w == W_CUTLASS) desc = form == 1 ? "受圆环之理赐福的海蓝圣剑, 剑锋流淌澄澈乐章" : form == 2 ? "镶嵌命运齿轮的深海骑士剑, 随悲恋交响轰鸣" : d.desc;
    SetText(id, 3, desc); SetText(id, 7, "专属武器: 与灵魂绑定, 无法出售, 遗失后会回到背包");
    // Dynamic damage readout in the weapon panel so every exclusive weapon shows real live numbers like vanilla weapons
    void* p = PlayerInst();
    if (p) {
        char fx[512]; double pw = Pow(p, w) * Growth(w);
        if (w == W_RH) {
            double extra = (form == 2 ? 0.9 : 0.5) * pw;
            double cap = 0.10 * Real(p, V_ENERGYMAX, 100); if (cap < 5) cap = 5;
            snprintf(fx, sizeof fx, "奥术弹: 每发最多消耗 %.0f 能量 (10%% 上限)#普攻追加%s造成 %.0f 伤害 (75%%ENG+25%%INT)#神圣射击 +1 轮, 施法能量 -10%%%s",
                cap, form == 2 ? "突刺爆发" : "粉色魔力弹", extra,
                form == 2 ? "#神圣砲击 +15%, Excellion 冷却 -25%" : form == 1 ? "#神圣砲击伤害 +15%" : "");
        } else if (w == W_BOW) {
            snprintf(fx, sizeof fx, "远程伤害按 75%% ENG + 25%% INT 计算#%s#光之箭 +1 轮, 治疗量 +10%%%s",
                form == 1 ? "普攻命中分裂出 3 支星光小箭" : form == 2 ? "普攻命中吸取 2% 伤害为生命" : "普攻命中开出小花",
                form == 1 ? "#救赎之箭冷却 -20%" : "");
        } else if (w == W_SHIELD) {
            snprintf(fx, sizeof fx, "攻击时盾中手枪射击造成 %.0f 伤害 (45%%×(75%%ENG+25%%INT))#时间停止 +1 秒, 时停中普攻伤害 +50%%%s",
                0.45 * pw, form == 1 ? "#时停结束时追加 50%% 累积伤害" : form == 2 ? "#断头铁轨 +1 条, 胶片回放 +10%%" : "");
        } else if (w == W_CUTLASS) {
            if (form == 0) snprintf(fx, sizeof fx, "单手高速剑: 近战已合并 75%%ENG+25%%INT#每第 3 次挥砍放出十字剑气造成 %.0f 伤害并回 2%% 生命#急板连斩 +1 道斩击", 0.55 * pw);
            else if (form == 1) snprintf(fx, sizeof fx, "单手圣剑: 近战已合并 75%%ENG+25%%INT#每第 2 次挥砍放出神圣剑气造成 %.0f 伤害, 回 2%% 生命并净化 0.5%% 污浊#急板连斩 +1 道, 潮汐十字斩冷却 -20%%", 0.70 * pw);
            else snprintf(fx, sizeof fx, "单手骑士剑: 近战已合并 75%%ENG+25%%INT#每次挥砍附带命运车轮切割造成 %.0f 伤害并吸取 2%% 生命#急板连斩 +1 道, 命运之轮冷却 -20%%", 0.45 * pw);
        } else {
            double lk = (form == 0 ? 0.4 : form == 1 ? 0.2 : 0.3) * pw;
            if (form == 0) snprintf(fx, sizeof fx, "镰刀形态: 近战已合并 75%%ENG+25%%INT#法术伤害 +20%%, 普攻伤害 -10%%#普攻附带 %.0f 雷击并回复 2%% 能量#光子长枪 +1 发, 按形态键切换形态", lk);
            else if (form == 1) snprintf(fx, sizeof fx, "双剑形态: 近战已合并 75%%ENG+25%%INT#攻速加快, 副手反手斩击造成 %.0f 伤害#普攻附带 %.0f 雷击#光子长枪 +1 发, 按形态键切换形态", 0.35 * pw, lk);
            else snprintf(fx, sizeof fx, "大剑形态: 近战已合并 75%%ENG+25%%INT#普攻伤害 +40%%, 每次攻击横斩造成 %.0f 伤害#普攻附带 %.0f 雷击, 法术伤害 -10%%#等离子斩舰刀 +15%%, 光子长枪 +1 发", 0.6 * pw, lk);
        }
        SetText(id, 4, fx); SetText(id, 5, fx);
    } else { SetText(id, 4, f.fx); SetText(id, 5, f.fx); }
    int spr = NanohaSprite(f.spr);
    if (spr >= 0) for (int fl : {18, 20, 35}) if (GGetReal(G_ITEMS, fl, id, -1) != spr) GSetReal(G_ITEMS, fl, id, spr);
    if (f.reach > 0) GSetReal(G_ITEMS, 113, id, f.reach);
    {   double two = (w == W_SHIELD || w == W_CUTLASS) ? 0 : 1;   // field 135: two-handed (shield and cutlass are 1H)
        if (GGetReal(G_ITEMS, 135, id, -1) != two) GSetReal(G_ITEMS, 135, id, two); }
    if (w == W_BARD) { static const double cd[3] = {60, 24, 80};   // field 89: swing time (frames): Haken / twin blades / Zamber
        if (GGetReal(G_ITEMS, 89, id, 0) != cd[form]) GSetReal(G_ITEMS, 89, id, cd[form]); }
    if (w == W_CUTLASS) { if (GGetReal(G_ITEMS, 89, id, 0) != 24) GSetReal(G_ITEMS, 89, id, 24); }
    GSetReal(G_ITEMS, 23, id, -4);   // no on-kill shine buff from the template
    // stat scaling (fields 96..102 = CON DEF ENG STR DEX SPD INT): 75% ENG + 25% INT, Bardiche/Cutlass +15% STR / DEX / SPD
    static const double sc[2][7] = {{0, 0, .75, 0, 0, 0, .25}, {0, 0, .75, .15, .15, .15, .25}};
    // the shield keeps the template's scaling: its block amount (ItemObject BlockAmount) is computed from these weights,
    // the pistol's damage uses Pow() on its own
    for (int k = 0; k < 7; k++) { double v = w == W_SHIELD ? GGetReal(G_ITEMS, 96 + k, f.tmpl, 0) : sc[w == W_BARD || w == W_CUTLASS][k]; if (GGetReal(G_ITEMS, 96 + k, id, -1) != v) GSetReal(G_ITEMS, 96 + k, id, v); }
}
static void DefineItems() {
    if (!s_items) return;
    for (int w = 0; w < W_N; w++) {
        const char* k = GGetStr(G_ITEMS, 0, ITEM0 + w);
        if (k && *k && strcmp(k, kW[w].key) && strcmp(k, "UninitialisedStringID")) { Log("WPN: item %d is taken (%s) -> weapons disabled", ITEM0 + w, k); s_items = false; return; }
    }
    for (int w = 0; w < W_N; w++) { ApplyForm(w, 0, true); s_form[w] = 0; }
    for (int id = ITEM0; id < ITEM0 + W_N; id++) GSetReal(G_IDENT, 0, id, 1);
    Log("WPN: items %d..%d defined (%d fields, sprites %d %d %d %d)", ITEM0, ITEM0 + W_N - 1, ItemRows(),
        NanohaSprite(kW[0].f[0].spr), NanohaSprite(kW[1].f[0].spr), NanohaSprite(kW[2].f[0].spr), NanohaSprite(kW[3].f[0].spr));
}

// a loaded save replaces the whole item table with its own (306 long): the four rows again, in their current forms
void WpnCheckTable() {
    if (!s_items) return;
    {   // IdentifiedItem (1 x 306 in a save): ours are always known
        RValue* g = GlobalSlot(G_IDENT);
        if (g && (g->kind & 0xFFFFFF) == VALUE_ARRAY && g->arr && g->arr->numRows > 0 && g->arr->rows[0].length < ITEM0 + W_N)
            for (int id = ITEM0; id < ITEM0 + W_N; id++) if (!GGet(G_IDENT, 0, id)) GSetReal(G_IDENT, 0, id, 1);
    }
    RValue* v = GlobalSlot(G_ITEMS); if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr || v->arr->numRows <= 0) return;
    bool ok = true; for (int r = 0; r < v->arr->numRows; r++) if (v->arr->rows[r].length < ITEM0 + W_N) { ok = false; break; }
    if (ok) { const char* k = GGetStr(G_ITEMS, 0, ITEM0); if (k && !strcmp(k, kW[0].key)) return; }
    for (int w = 0; w < W_N; w++) { int f = s_form[w] < 0 ? 0 : s_form[w]; ApplyForm(w, f, true); }
    for (int r = 0; r < v->arr->numRows; r++) for (int id = ITEM0; id < ITEM0 + W_N; id++) if (!GGet(G_ITEMS, r, id)) GSetReal(G_ITEMS, r, id, 0);
    Log("WPN: item table replaced (a save) -> weapons defined again");
}

// ---- classes ----
static int ClassRowOf(void* p, int cls) {   // the row of the class in the player's class list (learning order), -1 if not owned
    RValue* v = p ? InstVar(p, V_CLASSES) : nullptr;
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) return -1;
    for (int r = 0; r < v->arr->numRows; r++) { ArrayRow* row = &v->arr->rows[r];
        if (row->length > 0 && (row->arr[0].kind & 0xFFFFFF) == VALUE_REAL && (int)row->arr[0].real == cls) return r; }
    return -1;
}
static bool Owns(void* p, int cls) { return ModClassActive(cls) && ClassRowOf(p, cls) >= 0; }
int g_wpnForceForm[W_N] = {-1, -1, -1, -1, -1};   // autotest "wpnform <w> <f>"
static int FormFor(void* p, int w) {
    if (g_wpnForceForm[w] >= 0) return g_wpnForceForm[w];
    switch (w) {
    case W_RH: return Owns(p, C_EXCEED) ? 2 : PlayerClassSlotRank(C_NANOHA, 1) >= 2 ? 1 : 0;   // Divine Buster rank 2
    case W_BOW: return Owns(p, C_KRIEMHILD) ? 2 : Owns(p, C_ULTMADOKA) ? 1 : 0;
    case W_SHIELD: return Owns(p, C_HOMULILLY) ? 2 : Owns(p, C_DEVILHOMURA) ? 1 : 0;
    case W_BARD: return s_bdForm;   // chosen with the weapon form key (WpnCycleForm)
    case W_CUTLASS: return Owns(p, C_OKTAVIA) ? 2 : Owns(p, C_ENVOYSAYAKA) ? 1 : 0;
    }
    return 0;
}
// growth: +4% weapon damage per skill point in the branch (its six slots)
static double Growth(int w) {
    int c = kW[w].cls, pts = 0, comp = CompanionOf(c);
    for (int s = 0; s < 3; s++) { pts += PlayerClassSlotRank(c, s); if (comp >= 0) pts += PlayerClassSlotRank(comp, s); }
    return 1 + 0.04 * pts;
}

// ---- items in the world ----
struct Find { int item; int n; };
static void CountItem(void* inst, void* ctx) { Find* f = (Find*)ctx; if ((int)Real(inst, V_ITEMID, -1) == f->item) f->n++; }
static int ItemCount(int itemId) { Find f = {itemId, 0}; ForInstances(OBJ_ITEM, CountItem, &f); return f.n; }
// Rose bow: the player's arrows are arrows of light (a pink glow and a trail of petals / sparkles)
static std::map<int, std::pair<float, float>> s_arrowLast;
bool WpnIsPlayerArrow(int id) { return s_arrowLast.count(id) > 0; }   // a hit by one of the player's arrows is a weapon hit
static void ArrowFx(void* a, void* ctx) {
    int pid = *(int*)ctx; double own = Real(a, V_OWNER, -1), cst = Real(a, V_CASTER, -1);
    if ((int)own != pid && (int)cst != pid) return;
    int id = InstId(a); float x = PosX(a), y = PosY(a);
    auto it = s_arrowLast.find(id); float dx = 0, dy = 0;
    if (it != s_arrowLast.end()) { dx = x - it->second.first; dy = y - it->second.second; }
    s_arrowLast[id] = {x, y};
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 0.5f) { FxGlow(x, y, 6, 2, K_PINK, 0); return; }   // stuck in a wall / just fired
    float ux = dx / d, uy = dy / d;
    int bf = s_form[W_BOW] < 0 ? 0 : s_form[W_BOW];
    int cOuter = bf == 1 ? K_GOLD : bf == 2 ? K_DARK : K_PINK;
    int cCore = bf == 1 ? K_WHITE : bf == 2 ? K_RED : K_WHITE;
    int pk = bf == 1 ? (s_frame % 6 == 0 ? PK_FEATHER : PK_STAR) : bf == 2 ? PK_SHARD : (s_frame % 6 == 0 ? PK_PETAL : PK_STAR);
    // the shaft becomes light: Rose (pink petals), Goddess (white-gold feathers), Salvation (dark-purple/crimson shards)
    FxBeam(x - ux * 14, y - uy * 14, x + ux * 3, y + uy * 3, 3.5f, 2, cOuter, 0);
    FxBeam(x - ux * 11, y - uy * 11, x + ux * 3, y + uy * 3, 1.2f, 2, cCore, 0);
    FxGlow(x + ux * 2, y + uy * 2, 6, 2, cOuter, 0);
    if (s_frame % 2 == 0) FxPart(pk, x - ux * 10, y - uy * 10, -ux * 0.3f, -uy * 0.3f, 18, 0.8f, s_frame % 4 ? cOuter : cCore, 0, 0.01f);
}
struct EqScan { int owner; bool eq[W_N]; };
static void ScanEquip(void* inst, void* ctx) {
    EqScan* e = (EqScan*)ctx; int w = WeaponOfItem((int)Real(inst, V_ITEMID, -1)); if (w < 0) return;
    double own = Real(inst, V_OWNER, -1), eq = Real(inst, 718, 0);
    static double last[W_N] = {-9, -9, -9, -9, -9}; if ((int)own == e->owner && last[w] != eq) { last[w] = eq; DLog("WPN: item %d of the player, Equipped %g", ITEM0 + w, eq); }
    if ((int)own == e->owner && eq > 0) e->eq[w] = true;
}
static void Give(void* p, int w) {
    static GmlScript add = (GmlScript)FindScript("gml_Script_AddItemIDToInventory");
    if (!add || !p) return;
    RValue a[3] = {}, r = {}; RValue* aa[3] = {&a[0], &a[1], &a[2]};
    double v[3] = {(double)InstId(p), (double)(ITEM0 + w), 1};
    for (int i = 0; i < 3; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; }
    add(p, p, &r, 3, aa);
    Log("WPN: gave %s (item %d) -> %g", kW[w].key, ITEM0 + w, (r.kind & 0xFFFFFF) == VALUE_REAL ? r.real : -1);
    FreeValue(&r);
    float x = PosX(p), y = PosY(p) - 8;
    FxRing(x, y, 4, 40, 30, K_PINK, 0); FxGlow(x, y, 24, 40, K_WHITE, 0);
    for (int k = 0; k < 12; k++) { float a2 = k * 0.5236f; FxPart(PK_STAR, x, y, cosf(a2) * 1.4f, sinf(a2) * 1.4f, 40, 1, K_GOLD, k, 0); }
    SfxPlay("transform", 0.8, 1.1, 0);
}
static void Transform(void* p, int w, int form) {
    float x = PosX(p), y = PosY(p) - 8;
    static const int col[W_N] = {K_PINK, K_PINK, K_HOMURA, K_GOLD, K_AQUA};
    FxGlow(x, y, 20, 30, K_WHITE, 0); FxRing(x, y, 6, 46, 34, K_GOLD, 0); FxRing(x, y, 2, 30, 24, col[w], 8);
    for (int k = 0; k < 16; k++) { float a = k * 0.3927f; FxPart(k & 1 ? PK_STAR : PK_SHARD, x + cosf(a) * 20, y + sinf(a) * 14, -cosf(a) * 0.8f, -sinf(a) * 0.6f, 36, 1, k & 1 ? K_GOLD : col[w], k, 0); }
    FxCircleAt(FxFamilyOf(w == W_RH ? "nanoha" : w == W_BOW ? "madoka" : w == W_SHIELD ? "homura" : w == W_CUTLASS ? "sayaka" : "fate"), x, y + 8, 1.2f, 40, K_WHITE, false, 0);
    SfxPlay(w == W_BARD ? "electric_on" : w == W_SHIELD ? "clock_on" : w == W_CUTLASS ? "sayaka_tempo" : "transform", 0.8, 1, 0);
    Log("WPN: %s -> form %d", kW[w].key, form);
}

// the attack button, read before the player's step (the game clears it when it attacks)
static bool s_press; static double s_pressX = -1;
void WpnInput(void* self) {
    if (!s_items || !self || self != PlayerInst()) return;
    bool pr = MousePressed(1), dn = MouseDown(1);
    if (pr || dn) { double y; s_press = true; MouseGui(&s_pressX, &y); }
}
// ---- every player step (KitTick) ----
void WpnTick(void* p) {
    if (!p || !s_items) return;
    s_frame++;
    // the first branch learned gives its weapon
    if (s_granted < 0) {
        int best = -1, row = 1 << 30;
        for (int w = 0; w < W_N; w++) if (ModClassActive(kW[w].cls)) { int r = ClassRowOf(p, kW[w].cls); if (r >= 0 && r < row) { row = r; best = w; } }
        if (best >= 0) { s_granted = best; s_lastFloor = Floor(); if (ItemCount(ITEM0 + best) == 0) Give(p, best); else Log("WPN: %s already carried", kW[best].key); }
    }
    // the weapon comes back if it is nowhere (trashed, left on another floor): two misses a second apart,
    // never in the two seconds after a floor change (the carried items are rebuilt then)
    int fl = Floor(); static int floorAt = -1000, miss = 0;
    if (fl != s_lastFloor) { floorAt = s_frame; s_lastFloor = fl; miss = 0; }
    if (s_granted >= 0 && s_frame % 60 == 0 && s_frame - floorAt > 120) {
        if (ItemCount(ITEM0 + s_granted) == 0) { if (++miss >= 2) { miss = 0; Log("WPN: the bound weapon was lost -> back in the bag"); Give(p, s_granted); } }
        else miss = 0;
    }
    // Riot Zamber: the off-hand blade only appears during its counter-swing (vanilla melee weapons are hidden while idle)
    if (Held(W_BARD) && s_form[W_BARD] == 1 && s_offSwing >= 0) {
        static int spr = -2; if (spr == -2) spr = NanohaSprite("wpn_bd_scythe");
        int t = s_frame - s_offSwing;
        if (t >= 0 && t < 10) {
            if (t == 0) {
                extern bool AimPoint(void*, float*, float*);
                float ax = 0, ay = 0;
                double f = Real(p, 732, 1); int sg = fabs(f) <= 1.5 ? (f < 0 ? -1 : 1) : (cos(f * 3.14159265 / 180) < 0 ? -1 : 1);
                if (AimPoint(p, &ax, &ay)) s_offAng = atan2f(ay - (PosY(p) - 6), ax - PosX(p));
                else s_offAng = sg > 0 ? 0.f : 3.14159265f;
            }
            if (t == 2) MgWeaponCut(p, 0.35 * Pow(p, W_BARD) * Growth(W_BARD));
            // counter-swing 110 deg across the aim angle (reverse arc of the main blade)
            float deg = -s_offAng * 57.29578f - 45.f + (-55.f + t * 12.2f);
            float ox = PosX(p) + cosf(s_offAng) * 4.f, oy = PosY(p) - 6.f + sinf(s_offAng) * 4.f;
            if (spr >= 0) FxSprite(spr, ox, oy, 0.9f, 0.9f, deg, 2, true);
        } else if (t >= 10) s_offSwing = -1;
    }
    if (Held(W_BOW)) { int pid = InstId(p); ForInstances(OBJ_ARROW, ArrowFx, &pid); if (s_arrowLast.size() > 200) s_arrowLast.clear(); }
    if (s_frame % 10 == 0) { EqScan e = {InstId(p), {}}; ForInstances(OBJ_ITEM, ScanEquip, &e); memcpy(s_equip, e.eq, sizeof s_equip); }
    // forms (and the texts again: a language reload rewrites the rows)
    if (s_frame % 30 == 0) for (int w = 0; w < W_N; w++) {
        int f = FormFor(p, w);
        if (f != s_form[w]) { bool show = s_form[w] >= 0 && (w == s_granted || Held(w)); ApplyForm(w, f, kW[w].f[f].tmpl != kW[w].f[s_form[w] < 0 ? 0 : s_form[w]].tmpl); s_form[w] = f; if (show) Transform(p, w, f); }
        else ApplyForm(w, f, false);
    }
    // basic attacks: Raising Heart's bolt / thrust, the shield's pistol, Zamber's sweep
    if (s_cd > 0) s_cd--;
    RValue* pz = GlobalSlot(G_PAUSED); bool paused = pz && (pz->kind & 0xFFFFFF) == VALUE_REAL && pz->real != 0;
    if (!paused && s_cd <= 0 && (Held(W_RH) || Held(W_SHIELD) || (Held(W_BARD) && s_form[W_BARD] >= 1) || Held(W_CUTLASS)) && s_press) {
        double mx = s_pressX, my = 0; double gw = GuiWidth();
        DLog("WPN: attack press at %.0f,%.0f (gui width %.0f)", mx, my, gw);
        if (mx >= 0 && (gw <= 0 || mx < gw * 0.66)) {   // over the dungeon, not the HUD
            if (Held(W_RH)) { double I = Pow(p, W_RH), g = Growth(W_RH); if (s_form[W_RH] == 2) MgWeaponThrust(p, 0.9 * I * g); else MgWeaponBolt(p, 0.5 * I * g); }
            if (Held(W_SHIELD)) MgWeaponPistol(p, 0.45 * Pow(p, W_SHIELD) * Growth(W_SHIELD));
            if (Held(W_BARD) && s_form[W_BARD] == 2) MgWeaponSlash(p, 0.6 * Pow(p, W_BARD) * Growth(W_BARD));
            if (Held(W_BARD) && s_form[W_BARD] == 1) s_offSwing = s_frame + 12;   // the other blade answers half a swing later (24-frame cycle)
            if (Held(W_CUTLASS) || Held(W_BARD)) KitOnMeleeSwing(p);
            if (Held(W_CUTLASS)) {
                int cf = s_form[W_CUTLASS] < 0 ? 0 : s_form[W_CUTLASS];
                double pw = Pow(p, W_CUTLASS) * Growth(W_CUTLASS);
                s_cutCount++;
                if (cf == 2) MgWeaponWheelCut(p, 0.45 * pw);
                else if (cf == 1 && s_cutCount % 2 == 0) { MgWeaponCrossSlash(p, 0.70 * pw, true); DealHeal(p, p, Real(p, V_HEALTHMAX, 30) * 0.02); MagicAddCorruptionPct(-0.5); }
                else if (cf == 0 && s_cutCount % 3 == 0) { MgWeaponCrossSlash(p, 0.55 * pw, false); DealHeal(p, p, Real(p, V_HEALTHMAX, 30) * 0.02); }
            }
            s_cd = (Held(W_BARD) && s_form[W_BARD] == 1) || Held(W_CUTLASS) ? 24 : Held(W_BARD) && s_form[W_BARD] == 2 ? 70 : 30;
            DLog("WPN: basic-attack extra (held %d %d %d %d %d)", Held(0), Held(1), Held(2), Held(3), Held(4));
        }
    }
    s_press = false;
    // Dark Soul Gem: the stopped time catches up
    if (!s_stopDmg.empty()) for (auto it = s_stopDmg.begin(); it != s_stopDmg.end();) {
        void* t = WorldInst(it->first);
        if (!t || !Alive(t)) { it = s_stopDmg.erase(it); continue; }
        if (StatusHas(t, ST_TIMESTOP)) { ++it; continue; }
        double d = it->second * 0.5; float x = PosX(t), y = PosY(t) - 6;
        for (int k = 0; k < 8; k++) { float a = k * 0.785f; FxPart(PK_SHARD, x, y, cosf(a) * 1.6f, sinf(a) * 1.6f, 20, 1, K_HOMURA, 0, 0); }
        FxRing(x, y, 2, 22, 16, K_DARK, 0); FxGlow(x, y, 12, 12, K_HOMURA, 0); SfxPlay("bind_lock", 0.5, 0.8, 0.1);
        it = s_stopDmg.erase(it);
        if (d > 0) { DLog("WPN: Dark Soul Gem: %.1f stored damage bursts", d); DealDamage(p, t, d, 0); }
    }
}

// ---- hooks used by the rest of the mod ----
int WpnExtraCasts(int ab) {
    if (ab == 194 && Held(W_RH)) return 1;      // Divine Shooter
    if (ab == 306 && Held(W_BOW)) return 1;     // Arrow of Light
    if (ab == 312 && Held(W_BARD)) return 1;    // Photon Lancer
    return 0;
}
double WpnEnergyCostMul() { return Held(W_RH) ? 0.9 : 1; }
double WpnCooldownMul(int ab) {
    if (ab == 336 && Held(W_RH) && s_form[W_RH] == 2) return 0.75;     // Excellion Buster
    if (ab == 322 && Held(W_BOW) && s_form[W_BOW] == 1) return 0.8;    // Arrow of Salvation
    if (ab == 386 && Held(W_CUTLASS) && s_form[W_CUTLASS] == 1) return 0.8;   // Tidal Cross
    if (ab == 383 && Held(W_CUTLASS) && s_form[W_CUTLASS] == 2) return 0.8;   // Wheel of Fate
    return 1;
}
double WpnHealMul() { return Held(W_BOW) ? 1.1 : 1; }
int WpnTimeStopExtra() { return Held(W_SHIELD) ? 60 : 0; }
int WpnRailExtra() { return Held(W_SHIELD) && s_form[W_SHIELD] == 2 ? 1 : 0; }
double WpnFilmMul() { return Held(W_SHIELD) && s_form[W_SHIELD] == 2 ? 1.1 : 1; }
int g_wpnShot;   // set while a weapon's own shot deals its damage: it counts as a basic attack
double WpnDamageMul(void* target, bool byP, bool spell, bool dot, int sab) {
    if (!byP || !target || !s_items) return 1;
    double m = 1;
    bool basic = (!spell && !dot) || g_wpnShot;
    if (basic && !g_wpnShot) for (int w = 0; w < W_N; w++) if (Held(w)) { m *= Growth(w); break; }
    if (sab == 195 && Held(W_RH) && s_form[W_RH] >= 1) m *= 1.15;                           // Divine Buster
    if (sab == 379 && Held(W_BARD) && s_form[W_BARD] == 2) m *= 1.15;                       // Zamber Breaker
    if (basic && Held(W_SHIELD) && StatusHas(target, ST_TIMESTOP)) m *= 1.5;                // basic attacks in stopped time
    if (Held(W_BARD)) {   // the three forms: Haken leans on spells, the twin blades on speed, Zamber on weight
        static const double sp[3] = {1.2, 1.0, 0.9}, ba[3] = {0.9, 1.0, 1.4};
        int f = s_form[W_BARD] < 0 ? 0 : s_form[W_BARD];
        if (spell && !g_wpnShot) m *= sp[f]; else if (basic) m *= ba[f];
    }
    return m;
}
// a hit of the player on an enemy, after the multipliers (amount = the damage it deals)
void WpnOnHit(void* target, bool spell, bool dot, double amount) {
    void* p = PlayerInst(); if (!p || !target || !s_items || dot) return;
    static int guard; if (guard) return; guard++;
    float x = PosX(target), y = PosY(target) - 6;
    DLog("WPN: hit %.1f (spell %d) held %d %d %d %d forms %d %d %d %d", amount, spell, Held(0), Held(1), Held(2), Held(3), s_form[0], s_form[1], s_form[2], s_form[3]);
    if (Held(W_SHIELD) && s_form[W_SHIELD] == 1 && StatusHas(target, ST_TIMESTOP) && amount > 0) s_stopDmg[InstId(target)] += amount;
    if (!spell) {
        if (Held(W_BOW)) {
            int bf = s_form[W_BOW] < 0 ? 0 : s_form[W_BOW];
            if (bf == 2) {   // Bow of Salvation: dark-purple/crimson grief burst + 2% lifesteal
                for (int k = 0; k < 6; k++) { float a = k * 1.0472f + Rnd01() * 0.3f;
                    FxPart(PK_SHARD, x, y, cosf(a) * 1.1f, sinf(a) * 1.1f, 32, 1.1f, k & 1 ? K_DARK : K_RED, 0, 0.01f); }
                FxGlow(x, y, 14, 18, K_DARK, 0); FxRing(x, y, 2, 18, 16, K_RED, 0);
                { static int last; if (s_frame - last > 8) { last = s_frame; SfxPlay("curse_pulse", 0.45, 1.2, 0.1); } }
                if (amount > 0) DealHeal(p, p, amount * 0.02);
            } else if (bf == 1) {   // Bow of the Goddess: white-gold starburst + 3 split arrows
                for (int k = 0; k < 6; k++) { float a = k * 1.0472f + Rnd01() * 0.2f;
                    FxPart(k & 1 ? PK_FEATHER : PK_STAR, x, y, cosf(a) * 0.9f, sinf(a) * 0.9f - 0.2f, 36, 1.2f, k & 1 ? K_WHITE : K_GOLD, 0, 0.01f); }
                FxGlow(x, y, 14, 18, K_GOLD, 0); FxRing(x, y, 2, 16, 14, K_WHITE, 0);
                { static int last; if (s_frame - last > 8) { last = s_frame; SfxPlay("petal_hit", 0.5, 1.35, 0.1); } }
                static int last; if (s_frame - last >= 8) { last = s_frame; MgWeaponSplit(p, target, amount * 0.35 + 0.2 * Pow(p, W_BOW)); }
            } else {   // Rose Bow: pink rose blooms
                for (int k = 0; k < 5; k++) { float a = k * 1.2566f + Rnd01() * 0.3f;
                    FxPart(PK_PETAL, x + cosf(a) * 2, y + sinf(a) * 2, cosf(a) * 0.35f, sinf(a) * 0.35f, 40, 1.4f, k & 1 ? K_PINK : K_WHITE, 0, 0);
                    FxPart(PK_PETAL, x, y, cosf(a + 0.6f) * 0.9f, sinf(a + 0.6f) * 0.9f - 0.4f, 46, 0.9f, K_PINK, 4, 0.02f); }
                FxPart(PK_STAR, x, y, 0, 0, 30, 1.2f, K_GOLD, 2, 0);
                FxGlow(x, y, 12, 18, K_PINK, 0); FxRing(x, y, 2, 14, 14, K_PINK, 0);
                { static int last; if (s_frame - last > 8) { last = s_frame; SfxPlay("petal_hit", 0.5, 1.2, 0.1); } }
                DLog("WPN: rose blooms");
            }
        }
        if (Held(W_BARD)) { static int last; if (s_frame - last >= 6) { last = s_frame;
            static const double lk[3] = {0.4, 0.2, 0.3}; int f = s_form[W_BARD] < 0 ? 0 : s_form[W_BARD];
            MgWeaponLightning(p, target, lk[f] * Pow(p, W_BARD) * Growth(W_BARD));
            if (f == 0) { RValue* e = InstVar(p, V_ENERGY); double mx = Real(p, V_ENERGYMAX, 0);   // Haken: 2% energy back
                if (e && (e->kind & 0xFFFFFF) == VALUE_REAL && e->real < mx) { e->real += 0.02 * mx; if (e->real > mx) e->real = mx; } } } }
        if (Held(W_CUTLASS)) {
            int cf = s_form[W_CUTLASS] < 0 ? 0 : s_form[W_CUTLASS];
            FxSparks(x, y, 4, 1.5f, 10, cf == 2 ? K_RED : K_AQUA, 0, 0.03f);
            if (cf == 2 && amount > 0) DealHeal(p, p, amount * 0.02);   // Wheel Sword of Fate: 2% lifesteal
        }
    }
    guard--;
}

// ---- save / load (with the other run data) ----
// the weapon form key: the held Bardiche changes form (Haken -> Riot Zamber -> Zamber)
void WpnCycleForm() {
    void* p = PlayerInst(); if (!p || !s_items) return;
    if (!Held(W_BARD) && s_granted != W_BARD && !ItemCount(ITEM0 + W_BARD)) return;
    s_bdForm = (s_bdForm + 1) % 3;
    int old = s_form[W_BARD] < 0 ? 0 : s_form[W_BARD];
    ApplyForm(W_BARD, s_bdForm, kW[W_BARD].f[s_bdForm].tmpl != kW[W_BARD].f[old].tmpl || s_bdForm == 1 || old == 1);
    s_form[W_BARD] = s_bdForm; Transform(p, W_BARD, s_bdForm);
}
void WpnReset() { s_bdForm = 0; s_granted = -1; s_lastFloor = -1; s_stopDmg.clear(); }
void WpnSave(const char* ini) { char b[16]; snprintf(b, sizeof b, "%d", s_granted); WritePrivateProfileStringA("Weapons", "Granted", b, ini); snprintf(b, sizeof b, "%d", s_bdForm); WritePrivateProfileStringA("Weapons", "BardicheForm", b, ini); }
void WpnLoad(const char* ini) { s_granted = GetPrivateProfileIntA("Weapons", "Granted", -1, ini); s_bdForm = GetPrivateProfileIntA("Weapons", "BardicheForm", 0, ini) % 3; s_lastFloor = Floor(); s_stopDmg.clear(); }
int WpnGranted() { return s_granted; }
void WpnDebugAttack() { s_press = true; s_pressX = 400; }   // autotest: as if the attack button was pressed
void WpnDebugHit(void* t, double amount) { if (t) WpnOnHit(t, false, false, amount); }   // autotest: as if a weapon hit landed
extern int g_wpnHeld;
void WpnDebugDrop() {   // autotest: DropItem on the held item
    static GmlScript drop = (GmlScript)FindScript("gml_Script_DropItem"); void* p = PlayerInst();
    if (!drop || !p || g_wpnHeld < 0) return;
    RValue a = {}, r = {}; RValue* aa[1] = {&a}; a.kind = VALUE_REAL; a.real = g_wpnHeld;
    void* it = FindInstance(g_wpnHeld); Log("WPN: test drop of %d (item %g, owner %g)", g_wpnHeld, Real(it, V_ITEMID, -1), Real(it, V_OWNER, -1));
    drop(p, p, &r, 1, aa); FreeValue(&r);
    Log("WPN: after drop: owner %g, equipped %g", Real(it, V_OWNER, -1), Real(it, 718, -1));
}
void WpnDebugGive(int w) { void* p = PlayerInst(); if (p && w >= 0 && w < W_N && s_items) Give(p, w); }
void WpnDebugRows() {
    RValue* v = GlobalSlot(G_ITEMS); if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) { Log("WPN: no item table"); return; }
    char b[1500] = ""; int m = 0;
    for (int r = 0; r < v->arr->numRows && m < 1400; r++) if (v->arr->rows[r].length != ITEM0 + W_N) m += snprintf(b + m, sizeof b - m, " %d:%d", r, v->arr->rows[r].length);
    Log("WPN: item table %p rows %d, rows not %d long:%s", (void*)v->arr, v->arr->numRows, ITEM0 + W_N, b);
}
void WpnDebugLog() { WpnDebugRows(); Log("WPN: items %d granted %d forms %d %d %d %d %d held %d %d %d %d %d", s_items, s_granted, s_form[0], s_form[1], s_form[2], s_form[3], s_form[4], Held(0), Held(1), Held(2), Held(3), Held(4)); }

// ---- hooks ----
static GmlScript o_InitItemData, o_WM, o_WR, o_WS, o_WSh, o_Worth, o_Arcane, o_PhysDmg, o_EnDmg;
static bool s_inPhysDmg;
// Exclusive weapons scaled by ENG/INT (Rose Bow 307, Bardiche 309): vanilla GetItemPhysicalDamage ignores ENG/INT,
// while GetItemEnergyDamage only fires if the item has stored energy (default 0). Folding GetItemEnergyDamage into
// GetItemPhysicalDamage makes the 75% ENG + 25% INT scaling actually apply to every bow shot / swing, and hiding
// GetItemEnergyDamage outside GetItemPhysicalDamage removes the unused "使用X能量造成X伤害" line from the panel.
static int ItemArgWeapon(int c, RValue** a) {
    for (int i = 0; i < c; i++) {
        if ((a[i]->kind & 0xFFFFFF) != VALUE_REAL) continue;
        int v = (int)a[i]->real;
        int w = WeaponOfItem(v); if (w >= 0) return w;
        if (v >= 100000) { void* it = FindInstance(v); if (it) { w = WeaponOfItem((int)Real(it, V_ITEMID, -1)); if (w >= 0) return w; } }
    }
    return -1;
}
static RValue* __cdecl h_EnDmg(void* s, void* o, RValue* r, int c, RValue** a) {
    if (s_items && !s_inPhysDmg) {
        int w = ItemArgWeapon(c, a);
        if (w == W_BOW || w == W_BARD || w == W_CUTLASS) { if (r) { FreeValue(r); r->kind = VALUE_REAL; r->real = 0; } return r; }
    }
    return o_EnDmg(s, o, r, c, a);
}
static RValue* __cdecl h_PhysDmg(void* s, void* o, RValue* r, int c, RValue** a) {
    RValue* out = o_PhysDmg(s, o, r, c, a);
    if (!s_items || !out || (out->kind & 0xFFFFFF) != VALUE_REAL || !o_EnDmg) return out;
    int w = ItemArgWeapon(c, a);
    if (w == W_BOW || w == W_BARD || w == W_CUTLASS) {
        RValue er = {};
        s_inPhysDmg = true;
        o_EnDmg(s, o, &er, c, a);
        s_inPhysDmg = false;
        if ((er.kind & 0xFFFFFF) == VALUE_REAL && er.real > 0) {
            static int lg; if (lg < 6) { lg++; DLog("WPN: GetItemPhysicalDamage w=%d phys=%.1f + en=%.1f -> %.1f", w, out->real, er.real, out->real + er.real); }
            out->real += er.real;
        }
        FreeValue(&er);
    }
    // Endless Spire Forge item upgrades (+15% damage per upgrade level on any vanilla or exclusive weapon!)
    if (c >= 2 && (a[1]->kind & 0xFFFFFF) == VALUE_REAL && a[1]->real >= 100000) {
        extern double SpireItemBonusMul(void*);
        void* it = FindInstance((int)a[1]->real);
        if (it) out->real *= SpireItemBonusMul(it);
    }
    return out;
}
// Raising Heart keeps the arcane staff's homing shot, but caps ExpendEnergy to 10% of max energy (handled in main.cpp)
bool g_inArcaneRH;
static RValue* __cdecl h_Arcane(void* s, void* o, RValue* r, int c, RValue** a) {
    if (!s_items || !PlayerInst() || !Held(W_RH)) return o_Arcane(s, o, r, c, a);
    g_inArcaneRH = true;
    RValue* x = o_Arcane(s, o, r, c, a);
    g_inArcaneRH = false;
    return x;
}
// the shop: an exclusive weapon is worth nothing -> "cannot sell" (CalculateItemWorth(item instance, ...))
static RValue* __cdecl h_Worth(void* s, void* o, RValue* r, int c, RValue** a) {
    static int lg; if (lg < 2) { lg++; Log("WPN: CalculateItemWorth argc %d a0 %g", c, c > 0 && (a[0]->kind & 0xFFFFFF) == VALUE_REAL ? a[0]->real : -1); }
    if (s_items && c >= 1 && (a[0]->kind & 0xFFFFFF) == VALUE_REAL) {
        void* it = a[0]->real >= 1000 ? FindInstance((int)a[0]->real) : nullptr;
        if (it && WeaponOfItem((int)Real(it, V_ITEMID, -1)) >= 0) { if (r) { FreeValue(r); r->kind = VALUE_REAL; r->real = 0; } return r; }
    }
    return o_Worth(s, o, r, c, a);
}
int g_wpnHeld = -1;   // research / autotest: the instance of the player's last held item
static void Seen(int c, RValue** a) {
    if (c < 4 || (a[0]->kind & 0xFFFFFF) != VALUE_REAL || (a[3]->kind & 0xFFFFFF) != VALUE_REAL) return;
    void* p = PlayerInst(); if (!p || (int)a[0]->real != InstId(p)) return;
    int inst = (int)a[3]->real; void* it = FindInstance(inst); if (!it) return;
    g_wpnHeld = inst;
    int w = WeaponOfItem((int)Real(it, V_ITEMID, -1)); if (w >= 0) s_seen[w] = s_frame;
}
static RValue* __cdecl h_WM(void* s, void* o, RValue* r, int c, RValue** a) {
    Seen(c, a);
    if (c >= 7 && (a[0]->kind & 0xFFFFFF) == VALUE_REAL && (a[6]->kind & 0xFFFFFF) == VALUE_REAL && a[6]->real > 0) {
        void* p = PlayerInst();
        if (p && (int)a[0]->real == InstId(p)) KitOnMeleeSwing(p);
    }
    return o_WM(s, o, r, c, a);
}
static RValue* __cdecl h_WR(void* s, void* o, RValue* r, int c, RValue** a) { Seen(c, a); return o_WR(s, o, r, c, a); }
static RValue* __cdecl h_WS(void* s, void* o, RValue* r, int c, RValue** a) { Seen(c, a); return o_WS(s, o, r, c, a); }
static RValue* __cdecl h_WSh(void* s, void* o, RValue* r, int c, RValue** a) { Seen(c, a); return o_WSh(s, o, r, c, a); }
static RValue* __cdecl h_InitItemData(void* s, void* o, RValue* r, int c, RValue** a) {
    RValue* x = o_InitItemData(s, o, r, c, a);
    DefineItems();
    return x;
}
static bool Hook(const char* n, void* fn, void** orig) {
    void* t = FindScript(n);
    if (!t || MH_CreateHook(t, fn, orig) != MH_OK || MH_EnableHook(t) != MH_OK) { Log("WPN: hook %s failed", n); *orig = nullptr; return false; }
    return true;
}
void WeaponsInit() {
    if (!PatchCap()) return;
    if (!Hook("gml_Script_InitItemData", (void*)h_InitItemData, (void**)&o_InitItemData)) return;
    s_items = true;
    Hook("gml_Script_CalculateItemWorth", (void*)h_Worth, (void**)&o_Worth);
    Hook("gml_Script_Staff_Script_Arcane", (void*)h_Arcane, (void**)&o_Arcane);
    Hook("gml_Script_GetItemEnergyDamage", (void*)h_EnDmg, (void**)&o_EnDmg);
    Hook("gml_Script_GetItemPhysicalDamage", (void*)h_PhysDmg, (void**)&o_PhysDmg);
    Hook("gml_Script_Wield_Melee", (void*)h_WM, (void**)&o_WM);
    Hook("gml_Script_Wield_Range", (void*)h_WR, (void**)&o_WR);
    Hook("gml_Script_Wield_Staff", (void*)h_WS, (void**)&o_WS);
    Hook("gml_Script_Wield_Shield", (void*)h_WSh, (void**)&o_WSh);
    Log("WPN: item cap 311, hooks set");
}
