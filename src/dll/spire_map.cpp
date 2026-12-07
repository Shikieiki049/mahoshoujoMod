// DredMod Endless Spire: 12..18-floor floating DAG Map generator, scrollable map UI & Act Choice UI.
#include "spire.h"
#include "gml.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

void DrawAlpha(double a);
RValue* GlobalSlot(int slot);
void DrawAlign(int h, int v);
void DrawRect(double x1, double y1, double x2, double y2, int col, bool outline);
void DrawText(double x, double y, const char* s, double scale, int col, double alpha);
void DrawSetFont(int id);
int HudFont(bool cjk);
void GuiVisibleRect(double* x0, double* y0, double* w, double* h);
bool MouseGui(double* x, double* y);
bool MousePressed(int btn);
void MouseClear(int btn);
bool KeyDown(int vk);
bool KeyPressed(int vk);
void KeyClear(int vk);
bool GmlDrawAvailable();
bool InputAvailable();
int NanohaSprite(const char* name);
void DrawSpriteExt(void* self, int spr, int sub, double x, double y, double xs, double ys, double rot, int col, double alpha);
bool DrawSpriteAvailable();
void DrawNativeTip(void* self, const char* text, double x, double y);
void SfxPlay(const char* name, double gain, double pitch, double vary);

const char* SpireNodeName(int nt) {
    static const char* kN[NT_COUNT] = {
        "战斗房", "大房团战", "精英房", "精英大房", "幕底Boss",
        "旅商军械", "附魔工坊", "营火休整", "奇遇事件", "宝藏房"
    };
    return nt >= 0 && nt < NT_COUNT ? kN[nt] : "未知节点";
}

static const char* NodeShort(int nt) {
    static const char* kS[NT_COUNT] = {
        "战", "大", "精", "血", "王", "商", "锻", "火", "?", "宝"
    };
    return nt >= 0 && nt < NT_COUNT ? kS[nt] : "?";
}

static int NodeColor(int nt) {
    // BGR
    switch (nt) {
    case NT_COMBAT:     return 0xC89664;
    case NT_BIG_COMBAT: return 0xFFE650;
    case NT_ELITE:      return 0x4650DC;
    case NT_BIG_ELITE:  return 0x3C3CFF;
    case NT_BOSS:       return 0x3C28C8;
    case NT_SHOP:       return 0x46D7FF;
    case NT_FORGE:      return 0xFFAA46;
    case NT_CAMPFIRE:   return 0x3C96FF;
    case NT_EVENT:      return 0xD264C8;
    case NT_TREASURE:   return 0x64DC78;
    default:            return 0xAAAAAA;
    }
}

static const char* NodeDesc(int nt) {
    switch (nt) {
    case NT_COMBAT:     return "普通战斗房#封闭单房 1-2 波敌人，清房得金币、宝箱与遗物三选一。";
    case NT_BIG_COMBAT: return "大房团战（高回报）#超大竞技场 3 波密集军团混战！#奖励：双倍金币/经验 + 高阶宝箱 + 遗物四选一（提升稀有率）。";
    case NT_ELITE:      return "精英战斗房#携带高创意精英词缀的强敌，必掉稀有/史诗遗物与极品箱。";
    case NT_BIG_ELITE:  return "精英大房·血战竞技场（最高回报）#超大房间 3-4 波双精英协同团战！#奖励：双宝石箱 + 连选 2 次遗物 + 赠送 1 次免费装备附魔/强化。";
    case NT_BOSS:       return "幕底 Boss 战#击败守关 Boss（或魔女领主）获得 Boss 核心遗物、全额回复并晋升下一幕！";
    case NT_SHOP:       return "旅商与军械房#原生旅商 + 4 件当幕原版装备货架 + 3 件模组遗物 + 净化污浊服务。";
    case NT_FORGE:      return "铁匠与附魔工坊#升级强化背包/身上原版装备、用原生前缀附魔重铸、或定向三选一打造高阶装备。";
    case NT_CAMPFIRE:   return "营火休整#四选一：回血清污浊 / 免费装备淬炼 / +2 自由属性点 / 冥想强化遗物。";
    case NT_EVENT:      return "奇遇事件#16 种奇幻地牢与魔女结界随机事件，风险与高收益并存。";
    case NT_TREASURE:   return "宝藏房#免战开启黄金宝石宝箱并获得免费遗物。";
    default:            return "";
    }
}

static int PickMiddleNodeType(int r, int rows, int act) {
    int roll = rand() % 100;
    if (r <= 1) {
        if (roll < 55) return NT_COMBAT;
        if (roll < 75) return NT_EVENT;
        if (roll < 88 && act >= 2) return NT_BIG_COMBAT;
        return NT_TREASURE;
    }
    // Mid-late rows: rich mix including Big Combat, Big Elite, Forge, Shop
    if (roll < 24) return NT_COMBAT;
    if (roll < 38) return NT_BIG_COMBAT;
    if (roll < 53) return NT_ELITE;
    if (roll < 63 && r >= 4) return NT_BIG_ELITE;
    if (roll < 75) return NT_EVENT;
    if (roll < 83) return NT_SHOP;
    if (roll < 91) return NT_FORGE;
    if (roll < 96) return NT_CAMPFIRE;
    return NT_TREASURE;
}

void SpireMapGenerate(int act, int seed) {
    if (seed) srand((unsigned)seed);
    SpireMap& m = g_spire.map;
    memset(&m, 0, sizeof m);
    // 12..18 rows floating: Act 1 = 12..14, Act 2+ = 14..18
    int minR = (act <= 1) ? 12 : 14;
    int maxR = (act <= 1) ? 14 : 18;
    m.rows = minR + (rand() % (maxR - minR + 1));
    m.curRow = -1;
    m.curCol = 0;

    int mid1 = m.rows / 3;
    int mid2 = (m.rows * 2) / 3;
    int preBoss = m.rows - 2;
    int bossRow = m.rows - 1;

    for (int r = 0; r < m.rows; r++) {
        if (r == 0) m.colCount[r] = 3;
        else if (r == bossRow) m.colCount[r] = 1;
        else if (r == preBoss) m.colCount[r] = 3;
        else m.colCount[r] = 3 + (rand() % 2); // 3 or 4 columns

        for (int c = 0; c < m.colCount[r]; c++) {
            SpireNode& nd = m.n[r][c];
            nd.visited = 0;
            nd.nextCount = 0;
            if (r == 0) nd.type = (c == 1 && act >= 2) ? NT_BIG_COMBAT : NT_COMBAT;
            else if (r == bossRow) nd.type = NT_BOSS;
            else if (r == preBoss) nd.type = (c == 0) ? NT_CAMPFIRE : (c == 1 ? NT_FORGE : NT_SHOP);
            else if (r == mid1) {
                static const int kM1[4] = {NT_TREASURE, NT_FORGE, NT_SHOP, NT_CAMPFIRE};
                nd.type = kM1[c % 4];
            } else if (r == mid2) {
                static const int kM2[4] = {NT_SHOP, NT_CAMPFIRE, NT_FORGE, NT_TREASURE};
                nd.type = kM2[c % 4];
            } else {
                nd.type = PickMiddleNodeType(r, m.rows, act);
            }
        }
    }

    // Connect DAG edges row r -> row r+1 with guaranteed reachability and no orphans
    for (int r = 0; r < m.rows - 1; r++) {
        int c0 = m.colCount[r], c1 = m.colCount[r + 1];
        bool covered[4] = {};
        for (int c = 0; c < c0; c++) {
            SpireNode& nd = m.n[r][c];
            int mapped = (c1 == 1) ? 0 : (c * (c1 - 1) / (c0 > 1 ? c0 - 1 : 1));
            nd.nextCol[nd.nextCount++] = mapped;
            covered[mapped] = true;
            // Add a branch edge to a neighbor column ~60% of the time
            if (c1 > 1 && (rand() % 100 < 65)) {
                int alt = (mapped + (rand() % 2 ? 1 : -1));
                if (alt < 0) alt = 1;
                if (alt >= c1) alt = c1 - 2;
                if (alt != mapped) {
                    nd.nextCol[nd.nextCount++] = alt;
                    covered[alt] = true;
                }
            }
        }
        // Guarantee every node on r+1 has at least one parent
        for (int k = 0; k < c1; k++) {
            if (!covered[k]) {
                int p = k < c0 ? k : (c0 - 1);
                SpireNode& nd = m.n[r][p];
                if (nd.nextCount < 4) nd.nextCol[nd.nextCount++] = k;
            }
        }
    }
    g_spire.mapScrollY = 0;
    Log("SPIRE: Generated Act %d DAG (%d rows, biome=%s)", act, m.rows, SpireBiomeName(g_spire.biome));
}

static bool IsNodeSelectable(int r, int c) {
    SpireMap& m = g_spire.map;
    if (m.curRow < 0) return r == 0;
    if (r != m.curRow + 1) return false;
    SpireNode& cur = m.n[m.curRow][m.curCol];
    for (int i = 0; i < cur.nextCount; i++) if (cur.nextCol[i] == c) return true;
    return false;
}

static void DrawLineSegClipped(double x1, double y1, double x2, double y2, double minY, double maxY, int col, double alpha) {
    double dx = x2 - x1, dy = y2 - y1;
    double dist = sqrt(dx * dx + dy * dy);
    int steps = (int)(dist / 6.0);
    if (steps < 2) steps = 2;
    DrawAlpha(alpha);
    for (int i = 0; i <= steps; i++) {
        double t = i / (double)steps;
        double px = x1 + dx * t, py = y1 + dy * t;
        if (py < minY || py > maxY) continue;
        DrawRect(px - 1.5, py - 1.5, px + 1.5, py + 1.5, col, false);
    }
    DrawAlpha(1);
}

void SpireMapDraw(void* self) {
    if (!GmlDrawAvailable() || !InputAvailable()) return;
    double vx, vy, vw, vh;
    GuiVisibleRect(&vx, &vy, &vw, &vh);
    double mx = -1, my = -1; MouseGui(&mx, &my);

    // Panel geometry centered in GUI
    double pw = 860, ph = 600;
    double px0 = vx + (vw - pw) * 0.5, py0 = vy + (vh - ph) * 0.5;
    double px1 = px0 + pw, py1 = py0 + ph;

    // Dark translucent backdrop
    DrawAlpha(0.84);
    DrawRect(vx, vy, vx + vw, vy + vh, 0x100A0C, false);
    DrawAlpha(0.96);
    DrawRect(px0, py0, px1, py1, g_spire.biome == BM_WITCH_LABYRINTH ? 0x1E101E : 0x1C1814, false);
    DrawAlpha(1.0);
    DrawRect(px0, py0, px1, py1, 0x46D7FF, true);
    DrawRect(px0 + 3, py0 + 3, px1 - 3, py1 - 3, 0x5A4838, true);

    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(1, 0);
    char hdr[160];
    snprintf(hdr, sizeof hdr, "无尽尖塔 · 第 %d 幕【%s】(%d 层)%s  |  已通关 %d 房",
        g_spire.act, SpireBiomeName(g_spire.biome), g_spire.map.rows,
        g_spire.loopCount > 0 ? " 【无尽轮回】" : "", g_spire.totalCleared);
    DrawText(px0 + pw * 0.5, py0 + 14, hdr, 1.5, 0x46D7FF, 1.0);
    DrawText(px0 + pw * 0.5, py0 + 38, "点击亮金色节点进入下一关  |  W/S 或右侧按钮滚图  |  按 M/ESC 或右上按钮关闭地图以加点整理", 1.05, 0xCCCCCC, 0.92);

    // Close Map button (top-right inside header) so player can allocate stats/classes/gear freely!
    double cbx0 = px1 - 156, cby0 = py0 + 10, cbx1 = px1 - 14, cby1 = py0 + 38;
    bool overClose = (mx >= cbx0 && mx <= cbx1 && my >= cby0 && my <= cby1);
    DrawRect(cbx0, cby0, cbx1, cby1, overClose ? 0x4A2E2E : 0x2A1E20, false);
    DrawRect(cbx0, cby0, cbx1, cby1, overClose ? 0xFFFFFF : 0x64FF8C, true);
    DrawAlign(1, 1);
    DrawText((cbx0 + cbx1) * 0.5, (cby0 + cby1) * 0.5, "关闭地图 · 加点(M)", 1.0, overClose ? 0xFFFFFF : 0x64FF8C, 1.0);
    if ((overClose && MousePressed(1)) || KeyPressed('M') || KeyPressed(27)) {
        if (overClose) MouseClear(1);
        KeyClear('M'); KeyClear(27);
        g_spire.phase = SP_ARENA_CLEAR;
        g_spire.portalOpen = true;
        RValue* pv = GlobalSlot(151); // G_PAUSED
        if (pv) { pv->kind = VALUE_REAL; pv->real = 0.0; }
        DrawAlign(0, 0);
        return;
    }

    // Scroll controls (auto-focus around curRow + manual W/S/Up/Down or buttons)
    SpireMap& m = g_spire.map;
    double rowGap = 62.0;
    double mapTop = py0 + 70, mapBot = py1 - 54;
    double viewH = mapBot - mapTop;
    double totalH = m.rows * rowGap + 60.0;
    double maxScroll = totalH > viewH ? (totalH - viewH) : 0;

    if (KeyDown('W') || KeyDown(38)) g_spire.mapScrollY += 10;
    if (KeyDown('S') || KeyDown(40)) g_spire.mapScrollY -= 10;
    if (g_spire.mapScrollY < 0) g_spire.mapScrollY = 0;
    if (g_spire.mapScrollY > (int)maxScroll) g_spire.mapScrollY = (int)maxScroll;

    // Up / Down scroll buttons on right side (Up = scroll toward higher floors / Boss; Down = scroll toward F1)
    double sbx = px1 - 48, sbu = mapTop + 8, sbd = mapBot - 38;
    bool overUp = (mx >= sbx && mx <= sbx + 34 && my >= sbu && my <= sbu + 30);
    bool overDn = (mx >= sbx && mx <= sbx + 34 && my >= sbd && my <= sbd + 30);
    DrawRect(sbx, sbu, sbx + 34, sbu + 30, overUp ? 0x5A4830 : 0x2E241E, false);
    DrawRect(sbx, sbu, sbx + 34, sbu + 30, 0x46D7FF, true);
    DrawAlign(1, 1); DrawText(sbx + 17, sbu + 15, "▲", 1.2, 0xFFFFFF, 1);
    DrawRect(sbx, sbd, sbx + 34, sbd + 30, overDn ? 0x5A4830 : 0x2E241E, false);
    DrawRect(sbx, sbd, sbx + 34, sbd + 30, 0x46D7FF, true);
    DrawText(sbx + 17, sbd + 15, "▼", 1.2, 0xFFFFFF, 1);
    if (MousePressed(1)) {
        if (overUp) { g_spire.mapScrollY += 120; if (g_spire.mapScrollY > (int)maxScroll) g_spire.mapScrollY = (int)maxScroll; MouseClear(1); }
        else if (overDn) { g_spire.mapScrollY -= 120; if (g_spire.mapScrollY < 0) g_spire.mapScrollY = 0; MouseClear(1); }
    }

    // Coordinate helper: row 0 at bottom, boss row at top!
    auto nodePos = [&](int r, int c, double* ox, double* oy) {
        int cnt = m.colCount[r];
        double areaW = pw - 180;
        double startX = px0 + 70;
        double x = (cnt <= 1) ? (startX + areaW * 0.5) : (startX + (c + 0.5) * (areaW / cnt));
        double y = (mapBot - 36) - r * rowGap + g_spire.mapScrollY;
        *ox = x; *oy = y;
    };

    // Draw edges first
    for (int r = 0; r < m.rows - 1; r++) {
        for (int c = 0; c < m.colCount[r]; c++) {
            double x1, y1; nodePos(r, c, &x1, &y1);
            SpireNode& nd = m.n[r][c];
            for (int e = 0; e < nd.nextCount; e++) {
                int nc = nd.nextCol[e];
                double x2, y2; nodePos(r + 1, nc, &x2, &y2);
                if ((y1 < mapTop - 20 && y2 < mapTop - 20) || (y1 > mapBot + 20 && y2 > mapBot + 20)) continue;
                bool activeEdge = (r == m.curRow && c == m.curCol);
                bool doneEdge = (nd.visited && m.n[r + 1][nc].visited);
                int col = activeEdge ? 0x46D7FF : (doneEdge ? 0x80A080 : 0x555048);
                DrawLineSegClipped(x1, y1, x2, y2, mapTop + 6, mapBot - 6, col, activeEdge ? 0.95 : 0.55);
            }
        }
    }

    // Draw nodes
    static int s_nodeSpr = -2;
    if (s_nodeSpr == -2) s_nodeSpr = NanohaSprite("spire_nodes_spr");
    int hovR = -1, hovC = -1;
    double hovX = 0, hovY = 0;

    for (int r = 0; r < m.rows; r++) {
        double ly0 = (mapBot - 36) - r * rowGap + g_spire.mapScrollY;
        if (ly0 < mapTop + 14 || ly0 > mapBot - 14) continue;
        // Row number label on left
        DrawAlign(0, 1);
        char rb[16]; snprintf(rb, sizeof rb, "F%d", r + 1);
        DrawText(px0 + 16, ly0, rb, 1.1, r == m.curRow + 1 ? 0x46D7FF : 0x888888, 0.9);

        for (int c = 0; c < m.colCount[r]; c++) {
            double x, y; nodePos(r, c, &x, &y);
            SpireNode& nd = m.n[r][c];
            bool sel = IsNodeSelectable(r, c);
            bool cur = (r == m.curRow && c == m.curCol);
            double rad = (nd.type == NT_BOSS || nd.type == NT_BIG_ELITE) ? 24 : 20;
            bool over = (mx >= x - rad && mx <= x + rad && my >= y - rad && my <= y + rad);
            if (over) { hovR = r; hovC = c; hovX = x; hovY = y; }

            int bg = nd.visited ? 0x263428 : (sel ? (over ? 0x483C28 : 0x32281E) : 0x1E1A18);
            int bd = cur ? 0x64FF8C : (sel ? 0x46D7FF : (nd.visited ? 0x64A064 : NodeColor(nd.type)));
            DrawAlpha(sel || cur || nd.visited ? 1.0 : 0.65);
            DrawRect(x - rad, y - rad, x + rad, y + rad, bg, false);
            DrawRect(x - rad, y - rad, x + rad, y + rad, bd, true);
            if (sel) DrawRect(x - rad - 2, y - rad - 2, x + rad + 2, y + rad + 2, 0x46D7FF, true);

            if (s_nodeSpr >= 0 && DrawSpriteAvailable()) {
                DrawSpriteExt(self, s_nodeSpr, nd.type, x, y, 1.8, 1.8, 0, 0xFFFFFF, sel || cur ? 1.0 : 0.75);
            } else {
                DrawAlign(1, 1);
                DrawText(x, y, NodeShort(nd.type), 1.35, NodeColor(nd.type), 1.0);
            }
            if (nd.visited) {
                DrawAlign(2, 2);
                DrawText(x + rad - 2, y + rad - 1, "v", 0.95, 0x64FF8C, 1.0);
            }
            if (sel && over && MousePressed(1)) {
                MouseClear(1);
                SfxPlay("spire_enter", 0.85, 1.0, 0.0);
                SpireRequestNode(r, c);
                return;
            }
        }
    }

    // Bottom legend
    DrawAlpha(1.0);
    DrawAlign(1, 1);
    DrawText(px0 + pw * 0.5, py1 - 24,
        "战:普通  大:大房团战(双倍奖)  精:精英  血:精英大房(双遗物+附魔)  商:旅商军械  锻:附魔工坊  火:营火  ?:奇遇  宝:宝箱  王:Boss",
        1.0, 0xD8D0C0, 0.95);

    if (hovR >= 0 && hovC >= 0) {
        SpireNode& nd = m.n[hovR][hovC];
        char tip[320];
        snprintf(tip, sizeof tip, "第 %d 层 · %s#%s", hovR + 1, SpireNodeName(nd.type), NodeDesc(nd.type));
        DrawNativeTip(self, tip, hovX + 26, hovY - 12);
    }
    DrawAlign(0, 0);
}

void SpireActChoiceDraw(void* self) {
    if (!GmlDrawAvailable() || !InputAvailable()) return;
    double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
    double mx = -1, my = -1; MouseGui(&mx, &my);

    double pw = 680, ph = 320;
    double px0 = vx + (vw - pw) * 0.5, py0 = vy + (vh - ph) * 0.5;
    DrawAlpha(0.86); DrawRect(vx, vy, vx + vw, vy + vh, 0x0C0810, false);
    DrawAlpha(0.96); DrawRect(px0, py0, px0 + pw, py0 + ph, 0x1C1420, false);
    DrawAlpha(1.0); DrawRect(px0, py0, px0 + pw, py0 + ph, 0x46D7FF, true);

    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(1, 0);
    char title[128];
    snprintf(title, sizeof title, "第 %d 幕已通关！选择第 %d 幕的前进路线", g_spire.act, g_spire.act + 1);
    DrawText(px0 + pw * 0.5, py0 + 20, title, 1.55, 0x46D7FF, 1.0);

    int nextDungeon = g_spire.act % 6; // cycles Castle/Cavern/Forge/Waterworks/Sewer/Lab
    double cw = 290, ch = 185, cy = py0 + 82;
    double c1x = px0 + 36, c2x = px0 + pw - 36 - cw;

    auto drawCard = [&](double x, const char* nm, const char* desc1, const char* desc2, int accent, bool* clicked) {
        bool over = (mx >= x && mx <= x + cw && my >= cy && my <= cy + ch);
        DrawRect(x, cy, x + cw, cy + ch, over ? 0x362C28 : 0x221C1A, false);
        DrawRect(x, cy, x + cw, cy + ch, over ? 0xFFFFFF : accent, true);
        DrawAlign(1, 0);
        DrawText(x + cw * 0.5, cy + 20, nm, 1.45, accent, 1.0);
        DrawText(x + cw * 0.5, cy + 68, desc1, 1.15, 0xEAEAEA, 1.0);
        DrawText(x + cw * 0.5, cy + 106, desc2, 1.05, 0xBBBBBB, 1.0);
        DrawText(x + cw * 0.5, cy + ch - 30, over ? ">>> 点击进入 <<<" : "点击选择", 1.15, accent, 1.0);
        if (over && MousePressed(1)) { MouseClear(1); *clicked = true; }
    };

    char dName[64]; snprintf(dName, sizeof dName, "常规地牢：%s", SpireBiomeName(nextDungeon));
    bool pickDungeon = false, pickWitch = false;
    drawCard(c1x, dName, "标准难度成长 · 原版三巨头 Boss", "稳定刷取装备、工坊附魔与全系遗物", 0xFFE650, &pickDungeon);
    drawCard(c2x, "高危路线：魔女结界幕", "魔女结界侵蚀 · 魔女领主 Boss", "双倍精英率 · 必掉灵魂宝石/结界稀有遗物", 0xC850FF, &pickWitch);

    if (pickDungeon || pickWitch) {
        g_spire.act++;
        g_spire.loopCount = (g_spire.act - 1) / 5;
        g_spire.phoenixUsedAct = false;
        g_spire.biome = pickWitch ? BM_WITCH_LABYRINTH : nextDungeon;
        if (g_spire.loopCount > 0) g_spire.loopAffix = 1 + (rand() % (LA_COUNT - 1));
        else g_spire.loopAffix = LA_NONE;
        if (g_spire.relics[RL_ETERNAL_CROWN] > 0) {
            // Eternal Crown: +3 random/all stats handled via stat hook scaled by act!
        }
        SpireMapGenerate(g_spire.act, (int)GetTickCount() + g_spire.act * 97);
        g_spire.phase = SP_MAP;
        SfxPlay(pickWitch ? "spire_witch_act" : "spire_enter", 0.9, 1.0, 0.0);
        SpireSaveRecords();
    }
    DrawAlign(0, 0);
}
