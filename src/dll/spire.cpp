// DredMod Endless Spire: Core state machine, Dual Entry (Main Menu + Floor-1 Rift Portal),
// Independent save slot (spire_save + spire_save.ini), permadeath records (spire_records.ini) & HUD overlay.
#include "spire.h"
#include "gml.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>

extern std::string g_modDir;
extern void* FindScript(const char* name);
RValue* InstVar(void* inst, int slot);
RValue* GlobalSlot(int slot);
int InstId(void* inst);
void* PlayerInst();
float PosX(void* inst); float PosY(void* inst);
double WorldReal(void* inst, int slot, double def);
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
bool KeyPressed(int vk);
void KeyClear(int vk);
bool GmlDrawAvailable();
bool InputAvailable();
int AssetIndex(const char* name);
void DrawSpriteExt(void* self, int spr, int sub, double x, double y, double xs, double ys, double rot, int col, double alpha);
bool DrawSpriteAvailable();
void SfxPlay(const char* name, double gain, double pitch, double vary);

enum { G_FLOOR = 65, G_MOUSE_SPR = 120, G_PAUSED = 151, V_HEALTH = 861 };

// Dredgers draws its native cursor in Camera_Draw_73 (world space), so Draw_GUI overlays cover it.
// Re-draw the native cursor on top of Spire modal UI panels in GUI space!
static void DrawSpireCursor(void* camSelf) {
    if (!GmlDrawAvailable() || !InputAvailable()) return;
    double mx = -1, my = -1;
    if (!MouseGui(&mx, &my)) return;
    static int s_curSpr = -2;
    if (s_curSpr == -2) s_curSpr = AssetIndex("cursor_spr");
    int spr = s_curSpr;
    if (spr < 0) {
        RValue* ms = GlobalSlot(G_MOUSE_SPR);
        if (ms && (ms->kind & 0xFFFFFF) == VALUE_REAL && ms->real >= 0) spr = (int)ms->real;
    }
    DrawAlpha(1.0);
    if (spr >= 0 && DrawSpriteAvailable()) {
        DrawSpriteExt(camSelf, spr, 0, mx, my, 2.0, 2.0, 0, 0xFFFFFF, 1.0);
    } else {
        DrawRect(mx - 1, my - 1, mx + 12, my + 12, 0x000000, false);
        DrawRect(mx, my, mx + 10, my + 10, 0x46D7FF, false);
        DrawRect(mx + 2, my + 2, mx + 6, my + 6, 0xFFFFFF, false);
    }
}

SpireState g_spire = {};
static DWORD s_menuSeenAt;
static void* s_menuSelf;

static std::string RecordsPath() { return g_modDir + "spire_records.ini"; }
static std::string SpireSaveSidePath() { return g_modDir + "saves\\spire_save.ini"; }

static void SetPaused(bool p) {
    RValue* v = GlobalSlot(G_PAUSED);
    if (v) { v->kind = VALUE_REAL; v->real = p ? 1.0 : 0.0; }
}

static bool IsOverlayPhase() {
    return g_spire.phase == SP_MAP || g_spire.phase == SP_RELIC_DRAFT || g_spire.phase == SP_EVENT ||
           g_spire.phase == SP_CAMPFIRE || g_spire.phase == SP_SHOP || g_spire.phase == SP_FORGE ||
           g_spire.phase == SP_ACT_CHOICE || g_spire.phase == SP_DEAD;
}

void SpireLoadRecords() {
    std::string p = RecordsPath();
    g_spire.bestAct = GetPrivateProfileIntA("Records", "BestAct", 0, p.c_str());
    g_spire.bestNodes = GetPrivateProfileIntA("Records", "BestNodes", 0, p.c_str());
    g_spire.bestKills = GetPrivateProfileIntA("Records", "BestKills", 0, p.c_str());
    g_spire.maxAscensionUnlocked = GetPrivateProfileIntA("Records", "MaxAscension", 0, p.c_str());
    g_spire.totalRuns = GetPrivateProfileIntA("Records", "TotalRuns", 0, p.c_str());
    char buf[128] = "";
    GetPrivateProfileStringA("Records", "Discovered", "", buf, sizeof buf, p.c_str());
    for (int i = 0; i < RL_COUNT && buf[i]; i++) g_spire.discoveredRelics[i] = (buf[i] == '1') ? 1 : 0;

    // Check whether an active independent spire_save exists
    std::string sp = SpireSaveSidePath();
    g_spire.hasSpireSave = (GetPrivateProfileIntA("Spire", "Active", 0, sp.c_str()) != 0);
    g_spire.savedAct = GetPrivateProfileIntA("Spire", "Act", 1, sp.c_str());
    g_spire.savedNodes = GetPrivateProfileIntA("Spire", "Cleared", 0, sp.c_str());
}

void SpireSaveRecords() {
    if (g_spire.act > g_spire.bestAct) g_spire.bestAct = g_spire.act;
    if (g_spire.totalCleared > g_spire.bestNodes) g_spire.bestNodes = g_spire.totalCleared;
    if (g_spire.totalKills > g_spire.bestKills) g_spire.bestKills = g_spire.totalKills;
    if (g_spire.act >= 2 && g_spire.ascension >= g_spire.maxAscensionUnlocked && g_spire.maxAscensionUnlocked < 10)
        g_spire.maxAscensionUnlocked = g_spire.ascension + 1;

    std::string p = RecordsPath();
    char b[32];
    snprintf(b, sizeof b, "%d", g_spire.bestAct); WritePrivateProfileStringA("Records", "BestAct", b, p.c_str());
    snprintf(b, sizeof b, "%d", g_spire.bestNodes); WritePrivateProfileStringA("Records", "BestNodes", b, p.c_str());
    snprintf(b, sizeof b, "%d", g_spire.bestKills); WritePrivateProfileStringA("Records", "BestKills", b, p.c_str());
    snprintf(b, sizeof b, "%d", g_spire.maxAscensionUnlocked); WritePrivateProfileStringA("Records", "MaxAscension", b, p.c_str());
    snprintf(b, sizeof b, "%d", g_spire.totalRuns); WritePrivateProfileStringA("Records", "TotalRuns", b, p.c_str());
    char disc[RL_COUNT + 1] = {};
    for (int i = 0; i < RL_COUNT; i++) disc[i] = g_spire.discoveredRelics[i] ? '1' : '0';
    WritePrivateProfileStringA("Records", "Discovered", disc, p.c_str());
}

void SpireLogRecords() {
    Log("SPIRE: Records bestAct=%d bestNodes=%d bestKills=%d maxAsc=%d runs=%d hasSave=%d",
        g_spire.bestAct, g_spire.bestNodes, g_spire.bestKills, g_spire.maxAscensionUnlocked, g_spire.totalRuns, (int)g_spire.hasSpireSave);
}

static void TriggerIndependentSave() {
    void* p = PlayerInst();
    static GmlScript sg = (GmlScript)FindScript("gml_Script_SaveGame");
    if (!sg || !p) return;
    RValue a = {}, r = {}; SetStr(&a, "spire_save");
    RValue* aa[1] = {&a};
    sg(p, p, &r, 1, aa);
    FreeValue(&a); FreeValue(&r);
    g_spire.hasSpireSave = true;
    g_spire.savedAct = g_spire.act;
    g_spire.savedNodes = g_spire.totalCleared;
    Log("SPIRE: saved independent slot 'spire_save' (Act %d, cleared %d)", g_spire.act, g_spire.totalCleared);
}

void SpireSave(const char* sideIni) {
    if (!sideIni || !*sideIni) return;
    WritePrivateProfileStringA("Spire", "Active", g_spire.active ? "1" : "0", sideIni);
    if (!g_spire.active) return;
    char b[64];
    snprintf(b, sizeof b, "%d", g_spire.act); WritePrivateProfileStringA("Spire", "Act", b, sideIni);
    snprintf(b, sizeof b, "%d", g_spire.loopCount); WritePrivateProfileStringA("Spire", "Loop", b, sideIni);
    snprintf(b, sizeof b, "%d", g_spire.biome); WritePrivateProfileStringA("Spire", "Biome", b, sideIni);
    snprintf(b, sizeof b, "%d", g_spire.loopAffix); WritePrivateProfileStringA("Spire", "LoopAffix", b, sideIni);
    snprintf(b, sizeof b, "%d", g_spire.ascension); WritePrivateProfileStringA("Spire", "Ascension", b, sideIni);
    snprintf(b, sizeof b, "%d", g_spire.totalCleared); WritePrivateProfileStringA("Spire", "Cleared", b, sideIni);
    snprintf(b, sizeof b, "%d", g_spire.totalKills); WritePrivateProfileStringA("Spire", "Kills", b, sideIni);
    snprintf(b, sizeof b, "%d", g_spire.freeEnchants); WritePrivateProfileStringA("Spire", "FreeEnchants", b, sideIni);
    snprintf(b, sizeof b, "%d %d %d", g_spire.map.rows, g_spire.map.curRow, g_spire.map.curCol);
    WritePrivateProfileStringA("Spire", "MapHead", b, sideIni);

    // Serialize relics
    char rel[512] = ""; int m = 0;
    for (int i = 0; i < RL_COUNT && m < 490; i++) m += snprintf(rel + m, sizeof rel - m, "%d,", g_spire.relics[i]);
    WritePrivateProfileStringA("Spire", "Relics", rel, sideIni);

    // Serialize DAG map rows
    for (int r = 0; r < g_spire.map.rows; r++) {
        char k[16], v[256] = ""; int mm = 0;
        snprintf(k, sizeof k, "Row%d", r);
        mm += snprintf(v + mm, sizeof v - mm, "%d:", g_spire.map.colCount[r]);
        for (int c = 0; c < g_spire.map.colCount[r]; c++) {
            SpireNode& nd = g_spire.map.n[r][c];
            mm += snprintf(v + mm, sizeof v - mm, "%d,%d,%d", nd.type, nd.visited, nd.nextCount);
            for (int e = 0; e < nd.nextCount; e++) mm += snprintf(v + mm, sizeof v - mm, ",%d", nd.nextCol[e]);
            mm += snprintf(v + mm, sizeof v - mm, ";");
        }
        WritePrivateProfileStringA("SpireMap", k, v, sideIni);
    }
    SpireSaveRecords();
}

void SpireLoad(const char* sideIni) {
    if (!sideIni || !*sideIni) return;
    bool act = GetPrivateProfileIntA("Spire", "Active", 0, sideIni) != 0;
    if (!act) { g_spire.active = false; g_spire.phase = SP_OFF; return; }

    g_spire.active = true;
    g_spire.act = GetPrivateProfileIntA("Spire", "Act", 1, sideIni);
    g_spire.loopCount = GetPrivateProfileIntA("Spire", "Loop", 0, sideIni);
    g_spire.biome = GetPrivateProfileIntA("Spire", "Biome", 0, sideIni);
    g_spire.loopAffix = GetPrivateProfileIntA("Spire", "LoopAffix", 0, sideIni);
    g_spire.ascension = GetPrivateProfileIntA("Spire", "Ascension", 0, sideIni);
    g_spire.totalCleared = GetPrivateProfileIntA("Spire", "Cleared", 0, sideIni);
    g_spire.totalKills = GetPrivateProfileIntA("Spire", "Kills", 0, sideIni);
    g_spire.freeEnchants = GetPrivateProfileIntA("Spire", "FreeEnchants", 0, sideIni);

    char mh[64] = "";
    GetPrivateProfileStringA("Spire", "MapHead", "12 -1 0", mh, sizeof mh, sideIni);
    sscanf(mh, "%d %d %d", &g_spire.map.rows, &g_spire.map.curRow, &g_spire.map.curCol);
    if (g_spire.map.rows < 12 || g_spire.map.rows > SPIRE_MAX_ROWS) SpireMapGenerate(g_spire.act, 0);
    else {
        for (int r = 0; r < g_spire.map.rows; r++) {
            char k[16], v[256] = "";
            snprintf(k, sizeof k, "Row%d", r);
            GetPrivateProfileStringA("SpireMap", k, "", v, sizeof v, sideIni);
            int cc = 0; const char* q = v;
            if (sscanf(q, "%d:", &cc) == 1) {
                q = strchr(q, ':'); if (q) q++;
                g_spire.map.colCount[r] = cc;
                for (int c = 0; c < cc && q && *q; c++) {
                    SpireNode& nd = g_spire.map.n[r][c];
                    int off = 0;
                    sscanf(q, "%d,%d,%d%n", &nd.type, &nd.visited, &nd.nextCount, &off);
                    q += off;
                    for (int e = 0; e < nd.nextCount && e < 4; e++) {
                        int nc = 0, o2 = 0;
                        if (sscanf(q, ",%d%n", &nc, &o2) == 1) { nd.nextCol[e] = nc; q += o2; }
                    }
                    const char* semi = strchr(q, ';');
                    q = semi ? semi + 1 : nullptr;
                }
            }
        }
    }

    char rel[512] = "";
    GetPrivateProfileStringA("Spire", "Relics", "", rel, sizeof rel, sideIni);
    memset(g_spire.relics, 0, sizeof g_spire.relics);
    const char* rq = rel;
    for (int i = 0; i < RL_COUNT && rq && *rq; i++) {
        g_spire.relics[i] = atoi(rq);
        rq = strchr(rq, ','); if (rq) rq++;
    }
    g_spire.tx0 = g_spire.ty0 = g_spire.tw = g_spire.th = 0;
    g_spire.portalOpen = false;
    g_spire.phase = SP_MAP;
    Log("SPIRE: loaded saved run Act %d, cleared %d, row %d/%d", g_spire.act, g_spire.totalCleared, g_spire.map.curRow + 1, g_spire.map.rows);
}

void SpireShowToast(const char* msg, int frames) {
    if (!msg) return;
    snprintf(g_spire.toastText, sizeof g_spire.toastText, "%s", msg);
    g_spire.toastTimer = frames > 0 ? frames : 120;
}

void SpireAdvanceAct(int newBiome) {
    g_spire.act++;
    g_spire.loopCount = (g_spire.act - 1) / 5;
    g_spire.phoenixUsedAct = false;
    g_spire.biome = newBiome;
    if (g_spire.loopCount > 0) g_spire.loopAffix = 1 + (rand() % (LA_COUNT - 1));
    else g_spire.loopAffix = LA_NONE;
    SpireStationsClear();
    SpireMapGenerate(g_spire.act, (int)GetTickCount() + g_spire.act * 97);
    g_spire.mapScrollY = 0;
    g_spire.phase = SP_MAP;
    SfxPlay(newBiome == BM_WITCH_LABYRINTH ? "spire_witch_act" : "spire_enter", 0.9, 1.0, 0.0);
    TriggerIndependentSave();
    SpireSaveRecords();
    Log("SPIRE: Advanced to Act %d (biome %d, loop %d, affix %d)", g_spire.act, g_spire.biome, g_spire.loopCount, g_spire.loopAffix);
}

void SpireReset() {
    g_spire.active = false;
    g_spire.phase = SP_OFF;
    g_spire.riftPlaced = false;
    g_spire.riftConfirmOpen = false;
    g_spire.pendingEnterRow = -1;
    g_spire.pendingEnterCol = -1;
    g_spire.toastTimer = 0;
    g_spire.toastText[0] = 0;
    g_spire.roomBuffActive = false;
    SpireStationsClear();
    SpireArenaReset();
    SpireItemUpgradeInit();
}

void SpireStartNewRun(void* player, bool keepPlayer) {
    (void)keepPlayer;
    SpireStationsClear();
    SpireArenaReset();
    SpireItemUpgradeInit();
    memset(g_spire.relics, 0, sizeof g_spire.relics);
    g_spire.active = true;
    g_spire.pendingMenuStart = false;
    g_spire.act = 1;
    g_spire.loopCount = 0;
    g_spire.totalCleared = 0;
    g_spire.totalKills = 0;
    g_spire.biome = BM_CASTLE;
    g_spire.loopAffix = LA_NONE;
    g_spire.freeEnchants = 0;
    g_spire.phoenixUsedAct = false;
    g_spire.riftPlaced = false;
    g_spire.riftConfirmOpen = false;
    g_spire.pendingEnterRow = -1;
    g_spire.pendingEnterCol = -1;
    g_spire.toastTimer = 0;
    g_spire.toastText[0] = 0;
    g_spire.roomBuffActive = false;
    g_spire.mapScrollY = 0;
    g_spire.totalRuns++;
    SpireMapGenerate(1, (int)GetTickCount());
    g_spire.phase = SP_MAP;
    SpireSaveRecords();
    if (player) TriggerIndependentSave();
    SfxPlay("spire_enter", 0.9, 1.0, 0.0);
    Log("SPIRE: Started new Endless Spire run (Ascension %d, %d rows in Act 1)", g_spire.ascension, g_spire.map.rows);
}

// Called from Draw_GUI (SpireMapDraw): defer heavy arena carving & UpdateFloor to Step (SpireTick)
void SpireRequestNode(int row, int col) {
    if (row < 0 || row >= g_spire.map.rows || col < 0 || col >= g_spire.map.colCount[row]) return;
    g_spire.pendingEnterRow = row;
    g_spire.pendingEnterCol = col;
    g_spire.phase = SP_ARENA_PREP;
    SetPaused(false);
}

void SpireEnterNode(int row, int col) {
    void* p = PlayerInst(); if (!p) return;
    if (row < 0 || row >= g_spire.map.rows || col < 0 || col >= g_spire.map.colCount[row]) return;
    g_spire.pendingEnterRow = -1;
    g_spire.pendingEnterCol = -1;
    g_spire.map.curRow = row;
    g_spire.map.curCol = col;
    SpireNode& nd = g_spire.map.n[row][col];
    nd.visited = 1;
    SetPaused(false);
    SpireArenaBuild(p, nd.type, g_spire.biome, g_spire.act, row);
}

void SpireFinishNode() {
    // If Boss was cleared -> Act Choice panel! Otherwise open Spire Map & auto-save spire_save
    if (g_spire.curNodeType == NT_BOSS) {
        g_spire.phase = SP_ACT_CHOICE;
    } else {
        g_spire.phase = SP_MAP;
        int autoScroll = (g_spire.map.curRow - 1) * 62;
        if (autoScroll < 0) autoScroll = 0;
        g_spire.mapScrollY = autoScroll;
    }
    TriggerIndependentSave();
    SpireSaveRecords();
}

void SpireOnPlayerDeath(void* player) {
    if (!g_spire.active) return;
    if (SpireRelicPreventDeath(player)) return;
    g_spire.phase = SP_DEAD;
    SpireSaveRecords();
    // Classic roguelike permadeath: remove independent spire_save sidecar ONLY (never touches vanilla autosave!)
    std::string sp = SpireSaveSidePath();
    WritePrivateProfileStringA("Spire", "Active", "0", sp.c_str());
    g_spire.hasSpireSave = false;
    Log("SPIRE: Run ended in death at Act %d, cleared %d nodes, kills %d", g_spire.act, g_spire.totalCleared, g_spire.totalKills);
}

// Called from Character_Step_0 every frame
void SpireTick(void* player) {
    if (!player) return;

    // If user clicked "New Endless Spire" in main menu, activate as soon as player enters MainRoom
    if (g_spire.pendingMenuStart && !g_spire.active) {
        SpireStartNewRun(player, true);
        return;
    }

    if (!g_spire.active) {
        // Vanilla mode Floor 1: place the Endless Rift Portal 3 tiles north-east of starting spawn
        RValue* fl = GlobalSlot(G_FLOOR);
        int floorNum = (fl && (fl->kind & 0xFFFFFF) == VALUE_REAL) ? (int)fl->real : 1;
        if (floorNum == 1) {
            if (!g_spire.riftPlaced) {
                g_spire.riftPlaced = true;
                g_spire.riftX = PosX(player) + 42.f;
                g_spire.riftY = PosY(player) - 24.f;
                Log("SPIRE: Floor-1 Rift Portal placed at %.0f,%.0f", g_spire.riftX, g_spire.riftY);
            }
            float dx = PosX(player) - g_spire.riftX, dy = PosY(player) - g_spire.riftY;
            if (!g_spire.riftConfirmOpen && dx * dx + dy * dy < 26.f * 26.f && (KeyPressed('E') || KeyPressed(13))) {
                KeyClear('E');
                g_spire.riftConfirmOpen = true;
            }
        } else {
            g_spire.riftPlaced = false;
            g_spire.riftConfirmOpen = false;
        }
        return;
    }

    // Execute deferred node transition cleanly inside Step (never inside Draw_GUI)
    if (g_spire.pendingEnterRow >= 0 && g_spire.pendingEnterCol >= 0) {
        int r = g_spire.pendingEnterRow, c = g_spire.pendingEnterCol;
        g_spire.pendingEnterRow = g_spire.pendingEnterCol = -1;
        SpireEnterNode(r, c);
        return;
    }

    // Pause simulation during UI overlays so enemies/DoTs never ambush the player
    if (IsOverlayPhase()) {
        SetPaused(true);
        return;
    }

    // Check player death
    if (WorldReal(player, V_HEALTH, 1) <= 0) {
        SpireOnPlayerDeath(player);
        return;
    }

    SpireArenaTick(player);
    SpireRelicTick(player);
    SpireStationsTick(player);

    // Quick toggle Spire Map when room is cleared (M key or walking into north exit portal; Boss rooms use dual physical Act portals)
    if (g_spire.phase == SP_ARENA_CLEAR) {
        bool hasArena = (g_spire.tw >= 10 && g_spire.th >= 10 && g_spire.tx0 > 0 && g_spire.ty0 > 0);
        bool walkExit = false;
        if (hasArena && g_spire.portalOpen && g_spire.curNodeType != NT_BOSS) {
            float dx = PosX(player) - g_spire.portalX, dy = PosY(player) - g_spire.portalY;
            walkExit = (dx * dx + dy * dy < 24.f * 24.f);
        }
        if (walkExit || KeyPressed('M')) {
            KeyClear('M');
            if (!hasArena || g_spire.map.curRow < 0) g_spire.phase = SP_MAP;
            else SpireFinishNode();
        }
    }
}

void SpireWorldDraw(void* self) {
    (void)self;
    SpireArenaDrawWorld();
}

// Main Menu buttons ("New Endless Spire" + "Continue Spire" + Ascension selector)
static void DrawMainMenuOverlay(void* camSelf) {
    (void)camSelf;
    if (!GmlDrawAvailable() || !InputAvailable()) return;
    double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
    double mx = -1, my = -1; MouseGui(&mx, &my);

    // Compact right-bottom banner on the main menu (never covers vanilla Start/Load/Options buttons)
    double bw = 270, bh = g_spire.hasSpireSave ? 176 : 132;
    double x0 = vx + vw - bw - 24, y0 = vy + vh - bh - 24;
    DrawAlpha(0.92); DrawRect(x0, y0, x0 + bw, y0 + bh, 0x1A141E, false);
    DrawAlpha(1.0);  DrawRect(x0, y0, x0 + bw, y0 + bh, 0x46D7FF, true);

    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(1, 0);
    DrawText(x0 + bw * 0.5, y0 + 10, "无尽尖塔 · 结界回廊", 1.35, 0x46D7FF, 1.0);
    char rec[96];
    snprintf(rec, sizeof rec, "最高: 第%d幕 %d房 | 进阶Lv.%d", g_spire.bestAct, g_spire.bestNodes, g_spire.ascension);
    DrawText(x0 + bw * 0.5, y0 + 34, rec, 0.95, 0xCCCCCC, 0.95);

    auto btn = [&](double y, const char* txt, int col) {
        bool over = (mx >= x0 + 14 && mx <= x0 + bw - 14 && my >= y && my <= y + 32);
        DrawRect(x0 + 14, y, x0 + bw - 14, y + 32, over ? 0x3C2E38 : 0x261E28, false);
        DrawRect(x0 + 14, y, x0 + bw - 14, y + 32, over ? 0xFFFFFF : col, true);
        DrawAlign(1, 1); DrawText(x0 + bw * 0.5, y + 16, txt, 1.05, over ? 0xFFFFFF : col, 1.0);
        if (over && MousePressed(1)) { MouseClear(1); return true; }
        return false;
    };

    char startLbl[64];
    snprintf(startLbl, sizeof startLbl, g_spire.pendingMenuStart ? "（已选）无尽模式 (点新游戏开局)" : "切换无尽尖塔开局");
    if (btn(y0 + 58, startLbl, g_spire.pendingMenuStart ? 0x64FF8C : 0xFFE650)) {
        g_spire.pendingMenuStart = !g_spire.pendingMenuStart;
        SfxPlay("spire_relic_pick", 0.8, 1.0, 0.0);
    }

    // Ascension cycler
    char ascLbl[48];
    snprintf(ascLbl, sizeof ascLbl, "进阶挑战: Lv.%d / %d (点击切换)", g_spire.ascension, g_spire.maxAscensionUnlocked);
    if (btn(y0 + 96, ascLbl, 0xD264C8)) {
        g_spire.ascension = (g_spire.ascension + 1) % (g_spire.maxAscensionUnlocked + 1);
    }

    if (g_spire.hasSpireSave) {
        char contLbl[64];
        snprintf(contLbl, sizeof contLbl, "继续无尽档 (第%d幕 · %d房)", g_spire.savedAct, g_spire.savedNodes);
        if (btn(y0 + 134, contLbl, 0x64FF8C)) {
            static GmlScript lg = (GmlScript)FindScript("gml_Script_LoadGame");
            if (lg && s_menuSelf) {
                RValue a = {}, r = {}; SetStr(&a, "spire_save");
                RValue* aa[1] = {&a};
                lg(s_menuSelf, s_menuSelf, &r, 1, aa);
                FreeValue(&a); FreeValue(&r);
            }
        }
    }
    DrawAlign(0, 0);
}

void SpireNoteMenu(void* menuInst) {
    s_menuSelf = menuInst;
    s_menuSeenAt = GetTickCount();
}

void SpireGui(void* camSelf) {
    if (!GmlDrawAvailable()) return;
    void* p = PlayerInst();

    // Main Menu overlay (when no player instance exists & Menu was seen recently)
    if (!p && GetTickCount() - s_menuSeenAt < 300) {
        DrawMainMenuOverlay(camSelf);
        DrawSpireCursor(camSelf);
        return;
    }
    if (!p) return;

    // Vanilla Floor-1 Rift Portal confirmation dialog
    if (!g_spire.active && g_spire.riftPlaced) {
        double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
        int font = HudFont(true); if (font >= 0) DrawSetFont(font);
        float dx = PosX(p) - g_spire.riftX, dy = PosY(p) - g_spire.riftY;
        if (!g_spire.riftConfirmOpen && dx * dx + dy * dy < 38.f * 38.f) {
            DrawAlign(1, 0);
            DrawText(vx + vw * 0.5, vy + 82, "【无尽裂隙传送门】按 E 键带当前角色进入无尽尖塔模式", 1.25, 0xD264FF, 1.0);
            DrawAlign(0, 0);
        }
        if (g_spire.riftConfirmOpen && InputAvailable()) {
            double mx = -1, my = -1; MouseGui(&mx, &my);
            double pw = 520, ph = 210, px0 = vx + (vw - pw) * 0.5, py0 = vy + (vh - ph) * 0.5;
            DrawAlpha(0.84); DrawRect(vx, vy, vx + vw, vy + vh, 0x0C0810, false);
            DrawAlpha(0.96); DrawRect(px0, py0, px0 + pw, py0 + ph, 0x1E1424, false);
            DrawAlpha(1.0);  DrawRect(px0, py0, px0 + pw, py0 + ph, 0xD264FF, true);
            DrawAlign(1, 0);
            DrawText(px0 + pw * 0.5, py0 + 20, "踏入无尽尖塔 · 结界回廊？", 1.45, 0xD264FF, 1.0);
            DrawText(px0 + pw * 0.5, py0 + 64, "将携带当前角色、职业与装备进入无尽模式（独立存档，不覆盖原版档）", 1.05, 0xE0E0E0, 1.0);
            bool o1 = (mx >= px0 + 48 && mx <= px0 + 236 && my >= py0 + 132 && my <= py0 + 174);
            bool o2 = (mx >= px0 + 284 && mx <= px0 + 472 && my >= py0 + 132 && my <= py0 + 174);
            DrawRect(px0 + 48, py0 + 132, px0 + 236, py0 + 174, o1 ? 0x3C2C46 : 0x241A2C, false);
            DrawRect(px0 + 48, py0 + 132, px0 + 236, py0 + 174, 0x64FF8C, true);
            DrawAlign(1, 1); DrawText(px0 + 142, py0 + 153, "进入无尽尖塔！", 1.15, 0x64FF8C, 1.0);
            DrawRect(px0 + 284, py0 + 132, px0 + 472, py0 + 174, o2 ? 0x3A2A2A : 0x221A1A, false);
            DrawRect(px0 + 284, py0 + 132, px0 + 472, py0 + 174, 0xAAAAAA, true);
            DrawText(px0 + 378, py0 + 153, "留在原版地牢", 1.15, 0xDDDDDD, 1.0);
            if (MousePressed(1)) {
                if (o1) { MouseClear(1); g_spire.riftConfirmOpen = false; SpireStartNewRun(p, true); }
                else if (o2) { MouseClear(1); g_spire.riftConfirmOpen = false; }
            }
            DrawAlign(0, 0);
            DrawSpireCursor(camSelf);
        }
        return;
    }

    if (!g_spire.active) return;

    // Always draw compact Spire status strip & Relic HUD bar while in Endless Spire
    double vx, vy, vw, vh; GuiVisibleRect(&vx, &vy, &vw, &vh);
    int font = HudFont(true); if (font >= 0) DrawSetFont(font);
    DrawAlign(1, 0);
    char stateTxt[96];
    if (g_spire.phase == SP_ARENA_FIGHT) {
        snprintf(stateTxt, sizeof stateTxt, "波次 %d/%d · 剩余 %d 敌", g_spire.waveCur + 1, g_spire.waveMax, SpireArenaAliveCount());
    } else if (g_spire.phase == SP_ARENA_PREP) {
        snprintf(stateTxt, sizeof stateTxt, "敌人即将来袭...");
    } else if (g_spire.phase == SP_ARENA_CLEAR) {
        if (g_spire.curNodeType == NT_BOSS)
            snprintf(stateTxt, sizeof stateTxt, "首领已击败! 靠近左右传送门按 E 前往下一幕");
        else if (SpireStationsCount() > 0)
            snprintf(stateTxt, sizeof stateTxt, "靠近场景互动点按 E 交互 · 走北门或按 M 开图");
        else
            snprintf(stateTxt, sizeof stateTxt, "已清空! 自由加点整理 · 走北门或按 M 开图");
    } else {
        snprintf(stateTxt, sizeof stateTxt, "抉择中...");
    }
    char banner[192];
    snprintf(banner, sizeof banner, "无尽尖塔 第%d幕【%s】F%d/%d · %s  |  %s",
        g_spire.act, SpireBiomeName(g_spire.biome),
        g_spire.map.curRow + 1, g_spire.map.rows, SpireNodeName(g_spire.curNodeType), stateTxt);
    DrawAlpha(0.84); DrawRect(vx + 152, vy + 6, vx + 724, vy + 30, 0x161218, false);
    DrawAlpha(1.0);  DrawRect(vx + 152, vy + 6, vx + 724, vy + 30, 0x46D7FF, true);
    DrawText(vx + 438, vy + 10, banner, 1.0, 0xFFFFFF, 1.0);
    DrawAlign(0, 0);

    // Quick clickable "Open Map (M)" button right under the banner while cleared & roaming
    if (g_spire.phase == SP_ARENA_CLEAR && InputAvailable()) {
        double mx = -1, my = -1; MouseGui(&mx, &my);
        double bx0 = vx + 580, by0 = vy + 34, bx1 = vx + 724, by1 = vy + 58;
        bool over = (mx >= bx0 && mx <= bx1 && my >= by0 && my <= by1);
        DrawAlpha(0.92); DrawRect(bx0, by0, bx1, by1, over ? 0x3A3224 : 0x1E1A22, false);
        DrawAlpha(1.0);  DrawRect(bx0, by0, bx1, by1, over ? 0xFFFFFF : 0x64FF8C, true);
        DrawAlign(1, 1); DrawText((bx0 + bx1) * 0.5, (by0 + by1) * 0.5, "打开尖塔路线图 (M)", 0.95, over ? 0xFFFFFF : 0x64FF8C, 1.0);
        DrawAlign(0, 0);
        if (over && MousePressed(1)) {
            MouseClear(1);
            bool hasArena = (g_spire.tw >= 10 && g_spire.th >= 10 && g_spire.tx0 > 0 && g_spire.ty0 > 0);
            if (!hasArena || g_spire.map.curRow < 0) g_spire.phase = SP_MAP;
            else SpireFinishNode();
        }
    }

    SpireRelicHudDraw(camSelf);
    if (g_spire.phase == SP_ARENA_FIGHT) SpireBossHudDraw(camSelf);
    if (!IsOverlayPhase()) SpireStationsHudDraw(camSelf);

    // Phase-specific modal overlays
    switch (g_spire.phase) {
    case SP_MAP:         SpireMapDraw(camSelf); break;
    case SP_RELIC_DRAFT: SpireRelicDraftDraw(camSelf); break;
    case SP_EVENT:       SpireEventDraw(camSelf); break;
    case SP_CAMPFIRE:    SpireCampfireDraw(camSelf); break;
    case SP_SHOP:        SpireShopDraw(camSelf); break;
    case SP_FORGE:       SpireForgeDraw(camSelf); break;
    case SP_ACT_CHOICE:  SpireActChoiceDraw(camSelf); break;
    case SP_DEAD: {
        double pw = 520, ph = 260, px0 = vx + (vw - pw) * 0.5, py0 = vy + (vh - ph) * 0.5;
        DrawAlpha(0.86); DrawRect(vx, vy, vx + vw, vy + vh, 0x0A0406, false);
        DrawAlpha(0.96); DrawRect(px0, py0, px0 + pw, py0 + ph, 0x1E1014, false);
        DrawAlpha(1.0);  DrawRect(px0, py0, px0 + pw, py0 + ph, 0x3C28E6, true);
        DrawAlign(1, 0);
        DrawText(px0 + pw * 0.5, py0 + 22, "无尽尖塔 · 本局结算", 1.6, 0x3C28E6, 1.0);
        char s1[128], s2[128];
        snprintf(s1, sizeof s1, "抵达：第 %d 幕 (%s)  |  通关房间：%d  |  总击杀：%d", g_spire.act, SpireBiomeName(g_spire.biome), g_spire.totalCleared, g_spire.totalKills);
        snprintf(s2, sizeof s2, "历史最高：第 %d 幕 / %d 房（已自动写入局外记录并清理本局无尽档）", g_spire.bestAct, g_spire.bestNodes);
        DrawText(px0 + pw * 0.5, py0 + 82, s1, 1.15, 0xFFFFFF, 1.0);
        DrawText(px0 + pw * 0.5, py0 + 122, s2, 1.0, 0xCCCCCC, 1.0);
        double mx = -1, my = -1; MouseGui(&mx, &my);
        bool over = (mx >= px0 + 160 && mx <= px0 + 360 && my >= py0 + 184 && my <= py0 + 226);
        DrawRect(px0 + 160, py0 + 184, px0 + 360, py0 + 226, over ? 0x3C2228 : 0x26161A, false);
        DrawRect(px0 + 160, py0 + 184, px0 + 360, py0 + 226, 0x46D7FF, true);
        DrawAlign(1, 1); DrawText(px0 + 260, py0 + 205, "确认结束", 1.2, 0xFFFFFF, 1.0);
        if (over && MousePressed(1)) { MouseClear(1); SetPaused(false); g_spire.active = false; g_spire.phase = SP_OFF; }
        DrawAlign(0, 0);
        break;
    }
    default: break;
    }
    if (IsOverlayPhase()) DrawSpireCursor(camSelf);
}

void SpireInit() {
    g_spire.pendingEnterRow = -1;
    g_spire.pendingEnterCol = -1;
    SpireLoadRecords();
    SpireLogRecords();
    Log("SPIRE: Endless Spire module initialized (42 relics, 16 affixes, 16 events, 14 arena templates)");
}
