// DredMod autotest: DredMod\autotest.txt drives a whole test run from inside the game, one command per
// line, with no keyboard/mouse input and no window focus needed. Results go to DredMod\log.txt
// (lines starting with "AT:"). Only active when autotest.txt exists.
//
//   load <save>        main menu: LoadGame(<save>) exactly like the Load button ("autosave")
//   unpause            clear global Paused (a loaded game starts paused)
//   wait <frames>      let the game run (60 frames = 1 s)
//   force <classId>    treat the player as owning Witch (110) / Half-Witch (111) for the Damage hook; 0 = off
//   cast <abilityId>   spawn a rat on a free spot, cast the ability's own script at it, report after 2 s
//   notarget 0|1       cast with target = noone (the vanilla path that pays energy)
//   castall <from> <to> cast every ability id in the range
//   probe              log class rows + eligibility of the mod classes
//   exp                fill both experience bars
//   mark <text>        write a marker line
//   timeout <seconds>  hard limit for the whole run (default 240)
//   quit               end the process (no save)
#include "gml.h"
#include "spire.h"
#include "MinHook.h"
#include <windows.h>
#include <dbghelp.h>
#include <intrin.h>
#include <string>
#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern std::string g_modDir;
extern void* FindScript(const char* name);
void* PlayerInst();
float PosX(void* inst); float PosY(void* inst);
RValue* GlobalSlot(int slot);
int InstId(void* inst);
double HealthOf(void* inst);
RValue* InstVar(void* inst, int slot);
void* FindInstance(int id);
bool CastAbility(int id);
void DebugProbe();
void DebugFillExp();
extern int g_dbgForceClass, g_createCount;
extern void* g_dbgTarget;
int g_ratHp; int g_atCastId = -2; int g_atRatHits; double g_atRatRaw, g_atRatFirst; int g_noFormExtra; int g_atHits; double g_atDealt, g_atTaken;   // player's outgoing hits / raw damage, damage taken (Damage hook)

enum { G_PAUSED = 151, REPORT_FRAMES = 120 };
typedef void (__cdecl* EventFn)(void* self, void* other);
static EventFn o_MenuStep;
static int s_mvSlot[4], s_mvFrames[4], s_mvN; static double s_mvVal[4]; static int s_mvLog[8], s_mvLogN; static int s_holdFrames; static int s_dragX = -1, s_dragY = -1; static bool s_rbtn; static int s_hoverFrames; static int s_keyUp, s_keyUpIn; struct FindCtx { DWORD pid; HWND w; }; static BOOL CALLBACK BiggestWindow(HWND, LPARAM); static HWND s_gameWnd;
static GmlScript s_loadGame;
static std::vector<std::string> s_lines;
static size_t s_pc;
static int s_wait, s_frame, s_timeoutSec = 240, s_idleFrames;
static DWORD s_start;
static bool s_active;
static LARGE_INTEGER s_lastTick;
// pending cast report
struct Pending { int id; int frames; void* rat; double rat0, ratMin, hp0; bool ratDead; double en0, en1; };
static Pending s_rep;
static std::vector<int> s_castQueue;

static void Quit(const char* why) {
    Log("AT: quit (%s) after %d frames, %.1f s", why, s_frame, (GetTickCount() - s_start) / 1000.0);
    TerminateProcess(GetCurrentProcess(), 0);
}

static bool NewFrame() {   // menu + game steps both call in; advance once per ~frame
    LARGE_INTEGER now, f; QueryPerformanceCounter(&now); QueryPerformanceFrequency(&f);
    if (s_lastTick.QuadPart && (now.QuadPart - s_lastTick.QuadPart) * 1000 / f.QuadPart < 8) return false;
    s_lastTick = now; return true;
}

static void Report() {
    void* p = PlayerInst();
    double hp1 = HealthOf(p);
    extern int g_dbgTargetId;
    int ratId = (s_rep.rat && g_dbgTarget == s_rep.rat && HealthOf(s_rep.rat) > 0) ? g_dbgTargetId : 0;
    g_dbgTarget = nullptr; g_dbgTargetId = 0;
    static DWORD lastT; static int lastF; DWORD now = GetTickCount();
    double fps = lastT ? (s_frame - lastF) * 1000.0 / (now - lastT + 1) : 0; lastT = now; lastF = s_frame;
    Log("AT: RESULT ability %d: player hits %d, raw dmg %.1f | test rat %.1f -> %.1f | player HP %.1f -> %.1f (took %.1f) | created %d | %.0f fps | energy %.1f -> %.1f",
        s_rep.id, g_atHits, g_atDealt, s_rep.rat0, s_rep.ratMin, s_rep.hp0, hp1, g_atTaken, g_createCount, fps, s_rep.en0, s_rep.en1);
    extern double MagicSpellPowerMul(void*);
    Log("AT: RAT ability %d: rat hits %d (first %.2f, sum %.2f before x%.3f) | rat HP lost %.1f", s_rep.id, g_atRatHits, g_atRatFirst, g_atRatRaw,
        p ? MagicSpellPowerMul(p) : 0.0, s_rep.rat0 - s_rep.ratMin);
    s_rep.id = 0;
    // kill a surviving test rat through the game's own Damage (setting Health to 0 leaves a living
    // 0-HP rat that later spells keep hitting). Empty source = DoT-style, so no grief is charged.
    static GmlScript dmg = (GmlScript)FindScript("gml_Script_Damage");
    if (ratId && dmg && p) {
        RValue a[6] = {}, res = {};
        a[0].real = InstId(p); a[1].real = ratId; a[2].real = 9999; a[3].real = 0; a[5].real = 0;
        a[0].kind = a[1].kind = a[2].kind = a[3].kind = a[5].kind = VALUE_REAL;
        SetStr(&a[4], "");
        RValue* args[6] = {&a[0], &a[1], &a[2], &a[3], &a[4], &a[5]};
        dmg(p, p, &res, 6, args);
    }
}

static void StartCast(int id) {
    // same starting point for every spell: 60% HP (heals stay visible, nothing dies of grief)
    if (void* p = PlayerInst()) {
        RValue* h = InstVar(p, 861); RValue* hm = InstVar(p, 862);
        if (h && hm && (hm->kind & 0xFFFFFF) == VALUE_REAL) { h->kind = VALUE_REAL; h->real = (int)(hm->real * 0.6); }
    }
    s_rep = Pending{id, REPORT_FRAMES, nullptr, -1, -1, HealthOf(PlayerInst()), false, -1, -1};
    // full energy before every cast; the energy right after the cast = its cost
    if (void* p = PlayerInst()) {
        RValue* e = InstVar(p, 698); RValue* em = InstVar(p, 705);
        if (e && em && (em->kind & 0xFFFFFF) == VALUE_REAL) { e->kind = VALUE_REAL; e->real = em->real; s_rep.en0 = em->real; }
    }
    g_atHits = 0; g_atDealt = g_atTaken = 0; g_atRatHits = 0; g_atRatRaw = g_atRatFirst = 0; g_atCastId = id;
    if (!CastAbility(id)) { s_rep.id = 0; Log("AT: RESULT ability %d: SKIPPED (not an incantation; vanilla code path)", id); return; }
    s_rep.rat = g_dbgTarget;
    if (void* p = PlayerInst()) { RValue* e = InstVar(p, 698); if (e && (e->kind & 0xFFFFFF) == VALUE_REAL) s_rep.en1 = e->real; }
    s_rep.rat0 = s_rep.ratMin = s_rep.rat ? HealthOf(s_rep.rat) : -1;
}

static void TrackCast() {
    if (!s_rep.id) return;
    // g_dbgTarget is cleared by the debug watcher once the rat dies (it is destroyed soon after)
    if (s_rep.rat && g_dbgTarget == s_rep.rat) {
        double h = HealthOf(s_rep.rat);
        if (h < s_rep.ratMin) s_rep.ratMin = h;
        if (h <= 0) s_rep.ratDead = true;
        if (s_rep.frames == 1) Log("AT: rat at %.0f,%.0f", *(float*)((char*)s_rep.rat + 0xB4), *(float*)((char*)s_rep.rat + 0xB8));
    } else if (s_rep.rat) {
        s_rep.rat = nullptr;   // watcher let go (rat died or its window ended): stop reading the pointer
    }
    if (--s_rep.frames <= 0) Report();
}

static void DmgTest();
static void ClickStep(); static void StartClick(int gx, int gy); extern void* g_hudInst;
static int s_fakeX = -1, s_fakeY = -1, s_clickPhase;
static void Step(void* self, bool inGame) {
    ClickStep();
    if (!s_active || !NewFrame()) return;
    s_frame++;
    if ((int)(GetTickCount() - s_start) > s_timeoutSec * 1000) Quit("timeout");
    TrackCast();
    if (s_rep.id) return;   // wait for the running cast report
    if (!s_castQueue.empty()) { int id = s_castQueue.front(); s_castQueue.erase(s_castQueue.begin()); StartCast(id); return; }
    if (s_wait > 0) { s_wait--; return; }
    if (s_pc >= s_lines.size()) Quit("end of script");
    const std::string& line = s_lines[s_pc];
    char cmd[32] = {}, arg[200] = {};
    sscanf(line.c_str(), "%31s %199[^\r\n]", cmd, arg);
    std::string c = cmd;
    bool needGame = c == "fonts" || c == "girldress" || c == "girlgear" || c == "rawcast" || c == "castq" || c == "stats" || c == "fx" || c == "save" || c == "magic" || c == "magiclog" || c == "setvar" || c == "dmgtest" || c == "unpause" || c == "cast" || c == "castall" || c == "probe" || c == "exp" || c == "setupmg" || c == "classrank" || c == "dumparr";
    if (needGame && !(inGame && PlayerInst())) {   // not in a run yet: keep waiting (timeout covers hangs)
        if (++s_idleFrames % 300 == 0) Log("AT: still waiting for the game for '%s'", line.c_str());
        return;
    }
    s_idleFrames = 0;
    s_pc++;
    Log("AT: > %s", line.c_str());
    if (c == "load") {
        if (inGame || !s_loadGame) { Log("AT: load must run in the main menu"); s_pc--; return; }
        RValue a = {}, res = {}; SetStr(&a, arg[0] ? arg : "autosave");
        RValue* args[1] = {&a};
        s_loadGame(self, self, &res, 1, args);
    } else if (c == "unpause") {
        RValue* v = GlobalSlot(G_PAUSED);
        if (v) { v->kind = VALUE_REAL; v->real = 0; }
    } else if (c == "wait") s_wait = atoi(arg);
    else if (c == "force") g_dbgForceClass = atoi(arg);
    else if (c == "power") { extern int g_castPower; g_castPower = atoi(arg); }
    else if (c == "rank") { extern int g_castRank; g_castRank = atoi(arg); }
    else if (c == "notarget") { extern int g_castNoTarget; g_castNoTarget = atoi(arg); }
    else if (c == "cast") StartCast(atoi(arg));
    else if (c == "hudvar") { int slot = 0; double v = 0; sscanf(arg, "%d %lf", &slot, &v);   // hudvar 1007 1 = LearningClass
        if (g_hudInst) { RValue* r = InstVar(g_hudInst, slot); if (r) { FreeValue(r); r->kind = VALUE_REAL; r->real = v; } Log("AT: HUD var %d = %g", slot, v); } else Log("AT: no HUD instance"); }
    else if (c == "mouse") { int x = 0, y = 0, n = 0; sscanf(arg, "%d %d %d", &x, &y, &n); StartClick(x, y); s_clickPhase = 11; s_hoverFrames = n; }   // move only (mouse x y [frames to stay])
    else if (c == "click") { int x = 0, y = 0; sscanf(arg, "%d %d", &x, &y); StartClick(x, y); s_rbtn = false; }
    else if (c == "rclick") { int x = 0, y = 0; sscanf(arg, "%d %d", &x, &y); StartClick(x, y); s_rbtn = true; }
    else if (c == "drag") { int x = 0, y = 0, x2 = 0, y2 = 0; sscanf(arg, "%d %d %d %d", &x, &y, &x2, &y2); StartClick(x, y); s_holdFrames = 20;   // drag <x> <y> <x2> <y2>
        RECT r; GetClientRect(s_gameWnd, &r); if (r.right < 100) { r.right = 1280; r.bottom = 720; } s_dragX = x2 * r.right / 1280; s_dragY = y2 * r.bottom / 720; }
    else if (c == "setheld") { extern int g_wpnHeld; void* it = g_wpnHeld >= 0 ? FindInstance(g_wpnHeld) : nullptr; RValue* v = it ? InstVar(it, 960) : nullptr;   // setheld <itemId>: the held item becomes another item
        if (v) { SetReal(v, atof(arg)); Log("AT: held %d -> item %s", g_wpnHeld, arg); } else Log("AT: no held item"); }
    else if (c == "hold") { int x = 0, y = 0, n = 0; sscanf(arg, "%d %d %d", &x, &y, &n); StartClick(x, y); s_holdFrames = n; }   // hold <x> <y> <frames>
    else if (c == "key") {   // key <vk> [frames]: press (and hold for frames) a key
        int vk = 0, n = 2; sscanf(arg, "%d %d", &vk, &n);
        { FindCtx ctx = {GetCurrentProcessId(), nullptr}; EnumWindows(BiggestWindow, (LPARAM)&ctx); if (ctx.w) s_gameWnd = ctx.w; }
        if (s_gameWnd) { PostMessageA(s_gameWnd, WM_KEYDOWN, vk, 1); s_keyUp = vk; s_keyUpIn = n; }
    }
    else if (c == "menuvar") { int k = s_mvN < 4 ? s_mvN++ : 3; for (int i = 0; i < s_mvN; i++) if (s_mvFrames[i] <= 0) { k = i; break; } sscanf(arg, "%d %lf %d", &s_mvSlot[k], &s_mvVal[k], &s_mvFrames[k]); }
    else if (c == "girldress") { extern bool GirlDressUp(); GirlDressUp(); }   // as the Dress Up key
    else if (c == "girlgear") { extern bool GirlGearToggle(); GirlGearToggle(); }   // as the Show Equipment key
    else if (c == "girlbind") { extern void GirlKeysBind(int); GirlKeysBind(atoi(arg)); }   // girlbind <0 dress | 1 equipment>: as if its button was clicked
    else if (c == "menulog") { s_mvLogN = sscanf(arg, "%d %d %d %d %d %d %d %d", &s_mvLog[0], &s_mvLog[1], &s_mvLog[2], &s_mvLog[3], &s_mvLog[4], &s_mvLog[5], &s_mvLog[6], &s_mvLog[7]); }   // menulog <slots...>: log Menu variables when they change
    else if (c == "ifind") {   // ifind <key substring> <f1> [f2 ...]: item rows (G78) whose key contains it, with those fields
        char sub[64] = ""; int fs[8], nf = 0, used = 0; sscanf(arg, "%63s%n", sub, &used); const char* q = arg + used;
        while (nf < 8 && sscanf(q, "%d%n", &fs[nf], &used) == 1) { q += used; nf++; }
        for (int id = 0; id < 315; id++) { const char* k = GGetStr(78, 0, id); if (!k || (strcmp(sub, "*") && !strstr(k, sub))) continue;
            char b[1200]; int m = snprintf(b, sizeof b, "AT: item %d %s:", id, k);
            for (int i = 0; i < nf; i++) { const RValue* v = GGet(78, fs[i], id);
                if (!v) m += snprintf(b + m, sizeof b - m, " %d=-", fs[i]);
                else if ((v->kind & 0xFFFFFF) == VALUE_REAL) m += snprintf(b + m, sizeof b - m, " %d=%g", fs[i], v->real);
                else if ((v->kind & 0xFFFFFF) == VALUE_STRING && v->str) m += snprintf(b + m, sizeof b - m, " %d='%.60s'", fs[i], v->str->str);
                else m += snprintf(b + m, sizeof b - m, " %d=k%d", fs[i], v->kind & 0xFFFFFF); }
            Log("%s", b); }
    }
    else if (c == "grow") {   // grow <global> <col>: fields 0..47 of a global 2D table column (20 Ability_Data, 35 Class_Data)
        int g = 0, col = 0, f0 = 0, f1 = 48; sscanf(arg, "%d %d %d %d", &g, &col, &f0, &f1); char b[2600]; int m = snprintf(b, sizeof b, "AT: G%d col %d:", g, col);
        for (int f = f0; f < f1 && m < 2500; f++) { const RValue* v = GGet(g, f, col);
            if (!v) m += snprintf(b + m, sizeof b - m, " %d=-", f);
            else if ((v->kind & 0xFFFFFF) == VALUE_REAL) m += snprintf(b + m, sizeof b - m, " %d=%g", f, v->real);
            else if ((v->kind & 0xFFFFFF) == VALUE_STRING && v->str) m += snprintf(b + m, sizeof b - m, " %d='%.14s'", f, v->str->str);
            else m += snprintf(b + m, sizeof b - m, " %d=k%d", f, v->kind & 0xFFFFFF); }
        Log("%s", b); }
    else if (c == "classslot") { int cl = 0, sl = 0; sscanf(arg, "%d %d", &cl, &sl); extern GmlScript ReplaceClassSlotFn(); GmlScript f = ReplaceClassSlotFn(); void* p = PlayerInst();
        if (f && p) { RValue a[4] = {}, r = {}; RValue* aa[4]; double v[4] = {(double)InstId(p), (double)cl, (double)sl, 1};
            for (int i = 0; i < 4; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; } f(p, p, &r, 4, aa); Log("AT: ReplaceClassSlot(%d, %d)", cl, sl); } }
    else if (c == "desc") { int id = atoi(arg); const char* d = GGetStr(20, 2, id); Log("AT: desc %d: %s", id, d ? d : "(null)"); }
    else if (c == "getstr") { char sec[64] = {}, key[128] = {}, def[128] = {}; int na = sscanf(arg, "%63s %127s %127s", sec, key, def); static GmlScript gs = (GmlScript)FindScript("gml_Script_GetString");
        if (gs) { RValue a[3] = {}, r = {}; RValue* aa[3] = {&a[0], &a[1], &a[2]}; SetStr(&a[0], sec); SetStr(&a[1], key); if (na >= 3) SetStr(&a[2], def); else a[2].kind = VALUE_REAL; gs(PlayerInst(), PlayerInst(), &r, 3, aa);
            Log("AT: GetString(%s, %s) -> %s", sec, key, (r.kind & 0xFFFFFF) == VALUE_STRING && r.str ? r.str->str : "(not a string)"); } }
    else if (c == "garr") {   // garr <global slot>: first row of a global array
        int sl = atoi(arg); extern RValue* GlobalSlot(int); RValue* r = GlobalSlot(sl); char b[1600]; int m = snprintf(b, sizeof b, "AT: garr %d:", sl);
        if (r && (r->kind & 0xFFFFFF) == VALUE_ARRAY && r->arr) for (int rr = 0; rr < r->arr->numRows && rr < 3; rr++) { ArrayRow* row = &r->arr->rows[rr];
            m += snprintf(b + m, sizeof b - m, " | row %d len %d:", rr, row->length);
            for (int i = 0; i < row->length && i < 70 && m < 1500; i++) m += snprintf(b + m, sizeof b - m, " %g", (row->arr[i].kind & 0xFFFFFF) == VALUE_REAL ? row->arr[i].real : -999.0); }
        Log("%s", b); }
    else if (c == "learnclass") { int id = atoi(arg); static GmlScript lc = (GmlScript)FindScript("gml_Script_LearnClass"); void* p = PlayerInst();
        if (lc && p && id > 0) { RValue a[3] = {}, r = {}; RValue* aa[3]; double v[3] = {(double)InstId(p), (double)id, 0};
            for (int i = 0; i < 3; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; }
            lc(p, p, &r, 3, aa); FreeValue(&r); extern void CompanionEnsure(void*); CompanionEnsure(p);
            Log("AT: learned class %d", id); } }
    else if (c == "setrank") { int id = 0, sl = 0, v = 0; sscanf(arg, "%d %d %d", &id, &sl, &v); RValue* a = PlayerInst() ? InstVar(PlayerInst(), 485) : nullptr;
        if (a && (a->kind & 0xFFFFFF) == VALUE_ARRAY && a->arr) for (int r = 0; r < a->arr->numRows; r++) { ArrayRow* row = &a->arr->rows[r];
            if (row->length > sl + 1 && (int)row->arr[0].real == id) { row->arr[sl + 1].real = v; Log("AT: class %d slot %d rank -> %d", id, sl, v); } } }
    else if (c == "hurt") {   // hurt <amount>: a direct hit on the player (7 arguments, like a melee hit)
        static GmlScript dmg = (GmlScript)FindScript("gml_Script_Damage"); void* p = PlayerInst();
        if (dmg && p) { RValue a[7] = {}, r = {}; RValue* aa[7]; double v[7] = {-4, (double)InstId(p), atof(arg), 0, 0, 0, 0};
            for (int i = 0; i < 7; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; } SetStr(&a[4], "");
            double h0 = HealthOf(p); RValue* e = InstVar(p, 698); double e0 = e ? e->real : -1;
            dmg(p, p, &r, 7, aa); Log("AT: hurt %s: player HP %.2f -> %.2f, energy %.2f -> %.2f", arg, h0, HealthOf(p), e0, e ? e->real : -1); } }
    else if (c == "expend") { double pw = 10, k = 3; sscanf(arg, "%lf %lf", &pw, &k); static GmlScript ex = (GmlScript)FindScript("gml_Script_ExpendEnergy"); void* p = PlayerInst();
        if (ex && p) { RValue a[3] = {}, r = {}; RValue* aa[3]; double v[3] = {(double)InstId(p), pw, k}; for (int i = 0; i < 3; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; }
            RValue* e = InstVar(p, 698); double e0 = e ? e->real : -1; ex(p, p, &r, k < 0 ? 2 : 3, aa);   // k < 0: the staff form (caster, amount)
            Log("AT: ExpendEnergy(%g, %g) -> %g, energy %.1f -> %.1f", pw, k, (r.kind & 0xFFFFFF) == VALUE_REAL ? r.real : -1.0, e0, e ? e->real : -1); } }
    else if (c == "gset") { int g = 0, fl = 0, col = 0; double v = 0; sscanf(arg, "%d %d %d %lf", &g, &fl, &col, &v); GSetReal(g, fl, col, v); }
    else if (c == "peek") { unsigned va = strtoul(arg, nullptr, 16); RValue* v = (RValue*)(g_base + va - 0x400000);
        Log("AT: peek %x: kind %d real %g", va, v->kind & 0xFFFFFF, v->real); }
    else if (c == "gvar") {   // gvar <slot> [value]: read (and set) a global variable (44 CoinsCollected, 162 RaceTokens)
        int sl = 0; double v = 0; int n = sscanf(arg, "%d %lf", &sl, &v); extern RValue* GlobalSlot(int); RValue* r = GlobalSlot(sl);
        if (r && n == 2) { if ((r->kind & 0xFFFFFF) != VALUE_REAL) { r->kind = VALUE_REAL; } r->real = v; }
        Log("AT: gvar %d: kind %d real %g", sl, r ? r->kind & 0xFFFFFF : -1, r ? r->real : 0); }
    else if (c == "autokey") { extern void AutoKey(int); AutoKey(atoi(arg)); }   // autokey 0/1/2: Auto Cast / Record / Play Sequence key
    else if (c == "los") {   // los <dx> <dy> [n]: RaycastVision from the player to offsets (dx,dy)*1..n tiles; logs each value
        float dx = 0, dy = 0; int n = 1; sscanf(arg, "%f %f %d", &dx, &dy, &n); void* p = PlayerInst();
        extern double LosRaw(float, float, float, float); float px = PosX(p), py = PosY(p);
        char b[512]; int m = 0;
        for (int i = 1; i <= n && m < 480; i++) m += snprintf(b + m, sizeof b - m, " %d:%g", i, LosRaw(px, py - 6, px + dx * 16 * i, py - 6 + dy * 16 * i));
        Log("AT: los from %.0f,%.0f dir %g,%g:%s", px, py, dx, dy, b); }
    else if (c == "callv") {   // callv <gml_Script_name> <args...>: real arguments, "P" = the player's id; logs the result
        char nm[128] = {}; int off = 0; sscanf(arg, "%127s%n", nm, &off); const char* q = arg + off;
        RValue a[8] = {}; RValue* aa[8]; int n = 0; char tok[32]; int used = 0; void* p = PlayerInst();
        while (n < 8 && sscanf(q, "%31s%n", tok, &used) == 1) { q += used; a[n].kind = VALUE_REAL; a[n].real = !strcmp(tok, "P") && p ? InstId(p) : atof(tok); aa[n] = &a[n]; n++; }
        GmlScript s = (GmlScript)FindScript(nm); RValue r = {};
        if (s) s(p, p, &r, n, aa);
        Log("AT: callv %s (%d args) -> %s kind %d %g", nm, n, s ? "done" : "not found", r.kind & 0xFFFFFF, (r.kind & 0xFFFFFF) == VALUE_REAL ? r.real : 0.0); }
    else if (c == "call") {   // call <gml_Script_name>: run a script with no arguments (self = other = player or null)
        char nm[128] = {}; double av = 0; int n = sscanf(arg, "%127s %lf", nm, &av);
        GmlScript s = (GmlScript)FindScript(nm); void* p = PlayerInst(); RValue r = {}, a0 = {}; a0.kind = VALUE_REAL; a0.real = av; RValue* aa[1] = {&a0};
        if (s) s(p, p, &r, n >= 2 ? 1 : 0, n >= 2 ? aa : nullptr);
        Log("AT: call %s -> %s", arg, s ? "done" : "not found"); }
    else if (c == "aim") { void* p = PlayerInst(); if (p) { extern bool AimPoint(void*, float*, float*); float ax = 0, ay = 0; bool ok = AimPoint(p, &ax, &ay); RValue* x = InstVar(p, 249); RValue* y = InstVar(p, 250);
        Log("AT: aim player %.0f,%.0f AimX/Y %.1f,%.1f -> aim point %s %.0f,%.0f", *(float*)((char*)p + 0xB4), *(float*)((char*)p + 0xB8), x && (x->kind & 0xFFFFFF) == VALUE_REAL ? x->real : -1.0, y && (y->kind & 0xFFFFFF) == VALUE_REAL ? y->real : -1.0, ok ? "ok" : "none", ax, ay); } }
    else if (c == "realmouse") { int x = 0, y = 0; sscanf(arg, "%d %d", &x, &y); static POINT keep; static bool kept; if (x < 0) { if (kept) SetCursorPos(keep.x, keep.y); kept = false; } else { if (!kept) { GetCursorPos(&keep); kept = true; } SetCursorPos(x, y); } Log("AT: realmouse %d,%d", x, y); }   // physical screen px; -1 restores
    else if (c == "mousegui") { extern void MouseGuiLog(); MouseGuiLog(); }
    else if (c == "gaugetip") { extern int g_forceGaugeTip; g_forceGaugeTip = atoi(arg); }
    else if (c == "rathp") g_ratHp = atoi(arg);
    else if (c == "nocd") { extern int g_noCooldown; g_noCooldown = atoi(arg); }
    else if (c == "status") { extern void StatusLogAll(); StatusLogAll(); }
    else if (c == "world") { extern void WorldLog(); WorldLog(); }
    else if (c == "ownwitch") { extern int g_dbgOwnWitch; g_dbgOwnWitch = atoi(arg); }
    else if (c == "setupmg") {   // run the Magical Girl start setup (SetUp_Caster with PlayerClass = Magical Girl) on the player
        extern int NanohaClassId(); RValue* pc = GlobalSlot(155); void* p = PlayerInst();
        GmlScript g = (GmlScript)FindScript("gml_Script_SetUp_Caster");
        if (pc && p && g) { double was = pc->real; pc->real = NanohaClassId(); RValue a = {}, r = {}; a.kind = VALUE_REAL; a.real = InstId(p); RValue* aa[1] = {&a};
            g(p, p, &r, 1, aa); pc->real = was; Log("AT: setupmg done"); } else Log("AT: setupmg unavailable");
    }
    else if (c == "fonts") { extern void LogFonts(); LogFonts(); }
    else if (c == "trace") { extern void TraceInit(); TraceInit(); }
    else if (c == "noextra") { extern int g_noFormExtra; g_noFormExtra = atoi(arg); }
    else if (c == "rawcast") {   // rawcast <script> : vanilla incantation on yourself (caster = target = player)
        char sn[100] = {}; int rk = 2; sscanf(arg, "%99s %d", sn, &rk);
        GmlScript g = (GmlScript)FindScript((std::string("gml_Script_") + sn).c_str()); void* p = PlayerInst();
        if (g && p) { RValue a[4] = {}, r = {}; a[0].real = a[1].real = InstId(p); a[2].real = rk; a[3].real = 10; for (auto& v : a) v.kind = VALUE_REAL;
            RValue* aa[4] = {&a[0], &a[1], &a[2], &a[3]}; g(p, p, &r, 4, aa); Log("AT: rawcast %s done", arg); } else Log("AT: rawcast %s: not found", arg);
    }
    else if (c == "fx") { int a = 0, f = 0; sscanf(arg, "%d %d", &a, &f); extern void FxCast(int, int, int); FxCast(a, f, 1); }   // magic circle only, no spell
    else if (c == "stats") { void* p = PlayerInst(); static const int v[] = {540, 612, 1528, 710, 624, 1446, 944, 477, 1016}; static const char* n[] = {"CON", "DEF", "STR", "ENG", "DEX", "SPD", "INT", "CHM", "Level"};
        char b[300]; int m = snprintf(b, sizeof b, "AT: stats"); for (int i = 0; i < 9 && p; i++) { RValue* r = InstVar(p, v[i]); m += snprintf(b + m, sizeof b - m, " %s=%g", n[i], r && (r->kind & 0xFFFFFF) == VALUE_REAL ? r->real : -1); } Log("%s", b); }
    else if (c == "castq") { CastAbility(atoi(arg)); }   // cast now, no report (to chain spells)
    else if (c == "castall") {
        int a = 0, b = 0; sscanf(arg, "%d %d", &a, &b);
        for (int i = a; i <= b && i - a < 64; i++) s_castQueue.push_back(i);
    } else if (c == "probe") DebugProbe();
    else if (c == "classrank") { int id = 0, sl = 0; sscanf(arg, "%d %d", &id, &sl); extern int PlayerClassSlotRank(int, int); extern double MagicSpellPowerMul(void*);
        Log("AT: class %d slot %d rank %d, spell power x%.3f", id, sl, PlayerClassSlotRank(id, sl), PlayerInst() ? MagicSpellPowerMul(PlayerInst()) : 0.0); }
    else if (c == "companion") {   // companion <src> <dst> <ab1> <ab2> <ab3> <slot>: research - a Class_Data copy with other abilities, put in a class slot
        int src = 0, dst = 0, a1 = 0, a2 = 0, a3 = 0, sl = 0; sscanf(arg, "%d %d %d %d %d %d", &src, &dst, &a1, &a2, &a3, &sl);
        for (int f = 0; f < 64; f++) { const RValue* v = GGet(35, f, src); if (v) CopyValue(GArr(35, f, dst), v); }
        for (int f = 40; f < 64; f++) if (!GGet(35, f, src)) GSetReal(35, f, dst, 0); GSetStr(35, 0, dst, "DredModCompanion"); GSetReal(35, 4, dst, 0); GSetReal(35, 8, dst, a1); GSetReal(35, 9, dst, a2); GSetReal(35, 10, dst, a3);
        extern GmlScript ReplaceClassSlotFn(); GmlScript f = ReplaceClassSlotFn(); void* p = PlayerInst();
        if (f && p && sl > 0) { RValue a[4] = {}, r = {}; RValue* aa[4]; double v[4] = {(double)InstId(p), (double)dst, (double)sl, 1};
            for (int i = 0; i < 4; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; } f(p, p, &r, 4, aa); }
        Log("AT: companion class %d (copy of %d, abilities %d %d %d) -> slot %d", dst, src, a1, a2, a3, sl); }
    else if (c == "dumparr") {   // dumparr <slot>: a player instance variable, 2D array rows
        RValue* v = PlayerInst() ? InstVar(PlayerInst(), atoi(arg)) : nullptr;
        if (!v) Log("AT: var %s missing", arg);
        else if ((v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) Log("AT: var %s kind %d value %g", arg, v->kind & 0xFFFFFF, (v->kind & 0xFFFFFF) == VALUE_REAL ? v->real : 0.0);
        else for (int r = 0; r < v->arr->numRows; r++) { ArrayRow* row = &v->arr->rows[r]; char b[400]; int m = snprintf(b, sizeof b, "AT: var %s[%d] (len %d):", arg, r, row->length);
            for (int k = 0; k < row->length && k < 16 && m < 360; k++) m += snprintf(b + m, sizeof b - m, (row->arr[k].kind & 0xFFFFFF) == VALUE_REAL ? " %g" : " k%d", (row->arr[k].kind & 0xFFFFFF) == VALUE_REAL ? row->arr[k].real : (double)(row->arr[k].kind & 0xFFFFFF));
            Log("%s", b); }
    }
    else if (c == "buffrow") { extern void BuffDumpRow(int); BuffDumpRow(atoi(arg)); }
    else if (c == "dmgtest") DmgTest();
    else if (c == "magic") { double v = 0; int fm = -1; sscanf(arg, "%lf %d", &v, &fm); extern void MagicDebugSet(double, int); MagicDebugSet(v, fm); }
    else if (c == "save") { static GmlScript sg = (GmlScript)FindScript("gml_Script_SaveGame"); RValue a1 = {}, r1 = {}; SetStr(&a1, arg[0] ? arg : "autosave"); RValue* aa[1] = {&a1}; if (sg) sg(PlayerInst(), PlayerInst(), &r1, 1, aa); Log("AT: saved '%s'", arg); }
    else if (c == "magiclog") { extern void MagicDebugLog(); MagicDebugLog(); }
    else if (c == "shot") { extern bool ScreenSave(const char*); std::string f = g_modDir + (arg[0] ? arg : "shot.png"); Log("AT: screenshot %s -> %d", f.c_str(), (int)ScreenSave(f.c_str())); }
    else if (c == "setvar") {   // setvar <slot> <value>: player instance variable (944 INT, 710 ENG); clears the stat caches
        int slot = 0; double v = 0; sscanf(arg, "%d %lf", &slot, &v);
        if (void* p = PlayerInst()) { RValue* r = InstVar(p, slot); if (r) { r->kind = VALUE_REAL; r->real = v; }
            for (int c2 : {470, 471}) if (RValue* ck = InstVar(p, c2)) { ck->kind = VALUE_REAL; ck->real = 0; } }
    }
    else if (c == "exp") DebugFillExp();
    else if (c == "rat") { extern void* DebugSpawnRat(); void* r = DebugSpawnRat(); double hp = arg[0] ? atof(arg) : 1000;   // a sturdy target for FX shots
        if (r) { RValue* h = InstVar(r, 861); RValue* hm = InstVar(r, 862); if (h && hm) { h->kind = hm->kind = VALUE_REAL; h->real = hm->real = hp; } Log("AT: rat %d with %g HP", InstId(r), hp); extern void* g_dbgTarget; g_dbgTarget = r; } }
    else if (c == "ratspot") { extern int g_ratSpot; g_ratSpot = atoi(arg); }   // ratspot 1: rats behind a wall, 2: in sight, 0: default
    else if (c == "ratlog") { extern void* g_dbgTarget; void* r = g_dbgTarget; RValue* h = r ? InstVar(r, 861) : nullptr; Log("AT: rat hp %g %s", h && (h->kind & 0xFFFFFF) == VALUE_REAL ? h->real : -1, arg); }
    else if (c == "ratgone") { extern void* g_dbgTarget; if (g_dbgTarget) { *(float*)((char*)g_dbgTarget + 0xB4) = -20000; *(float*)((char*)g_dbgTarget + 0xB8) = -20000; } Log("AT: test rat moved away"); }
    else if (c == "aimrat") { extern int g_aimRat; extern void AutoAimForce(bool, float, float); g_aimRat = atoi(arg); if (!g_aimRat) AutoAimForce(false, 0, 0); }   // aimrat 1: casts aim at the test rat
    else if (c == "sfx") { char nm[64] = {}; double g = 1; sscanf(arg, "%63s %lf", nm, &g); SfxPlay(nm, g); }   // sfx <name> [gain]: play one of our sounds
    else if (c == "muted") { extern int g_muteVanillaSounds; Log("AT: vanilla sounds muted in our casts: %d", g_muteVanillaSounds); }
    else if (c == "dumpglobals") { extern void DumpGlobals(const char*); DumpGlobals(arg[0] ? arg : "at"); }
    else if (c == "additem") {   // additem <script> <a> [b] [c]: call an item script on the player with numeric args (research)
        char sc[64] = {}; double v[4] = {}; int n = sscanf(arg, "%63s %lf %lf %lf %lf", sc, &v[0], &v[1], &v[2], &v[3]) - 1;
        GmlScript f = (GmlScript)FindScript((std::string("gml_Script_") + sc).c_str()); void* p = PlayerInst();
        if (f && p && n > 0) { RValue a[4] = {}, r = {}; RValue* aa[4]; for (int i = 0; i < n; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i] == -77 ? InstId(p) : v[i]; aa[i] = &a[i]; }   // -77: the player's id
            f(p, p, &r, n, aa); Log("AT: %s(%d args) -> kind %d %g", sc, n, r.kind & 0xFFFFFF, (r.kind & 0xFFFFFF) == VALUE_REAL ? r.real : 0); }
        else Log("AT: additem: no script/player"); }
    else if (c == "kitrank") { extern int g_kitForceRank; g_kitForceRank = atoi(arg); }   // kitrank N: every second-row kit counts as rank N
    else if (c == "wpngive") { extern void WpnDebugGive(int); WpnDebugGive(atoi(arg)); }   // wpngive <0 RH | 1 bow | 2 shield | 3 Bardiche | 4 Cutlass>
    else if (c == "wpnform") { extern int g_wpnForceForm[5]; int w = 0, f = -1; sscanf(arg, "%d %d", &w, &f); if (w >= 0 && w < 5) g_wpnForceForm[w] = f; }   // wpnform <weapon> <form | -1 real>
    else if (c == "wpnattack") { extern void WpnDebugAttack(); WpnDebugAttack(); }
    else if (c == "wpnhit") { extern void WpnDebugHit(void*, double); extern void* g_dbgTarget; WpnDebugHit(g_dbgTarget, atof(arg)); }
    else if (c == "wpndrop") { extern void WpnDebugDrop(); WpnDebugDrop(); }
    else if (c == "pos") { void* p = PlayerInst(); RValue* tf = p ? InstVar(p, 1210) : nullptr; Log("AT: pos %s %.1f,%.1f tf %g", arg, p ? *(float*)((char*)p + 0xB4) : -1.f, p ? *(float*)((char*)p + 0xB8) : -1.f, tf && (tf->kind & 0xFFFFFF) == VALUE_REAL ? tf->real : -1); }
    else if (c == "wpncycle") { extern void WpnCycleForm(); WpnCycleForm(); }
    else if (c == "wpnlog") { extern void WpnDebugLog(); WpnDebugLog(); }
    else if (c == "wpndmg") { int id = atoi(arg); static GmlScript gp = (GmlScript)FindScript("gml_Script_GetItemPhysicalDamage"), ge = (GmlScript)FindScript("gml_Script_GetItemEnergyDamage"), gs = (GmlScript)FindScript("gml_Script_GetItemStat");
        void* p = PlayerInst();
        struct FItem { int id; int inst; } fi = {id, -1};
        extern int ForInstances(int, void (*)(void*, void*), void*);
        ForInstances(101, [](void* ins, void* ctx) {
            auto* f = (FItem*)ctx; if (f->inst >= 0) return;
            RValue* v = InstVar(ins, 960);
            if (v && (v->kind & 0xFFFFFF) == VALUE_REAL && (int)v->real == f->id) f->inst = InstId(ins);
        }, &fi);
        if (gp && ge && p && fi.inst >= 0) { RValue a[4] = {}, rp = {}, re = {}, rr = {}; RValue* aa[4]; double v[4] = {(double)InstId(p), (double)fi.inst, 1, 1};
            for (int i = 0; i < 4; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; }
            gp(p, p, &rp, 4, aa); ge(p, p, &re, 4, aa);
            if (gs) { RValue sa[2] = {}; sa[0].kind = sa[1].kind = VALUE_REAL; sa[0].real = fi.inst; sa[1].real = 113; RValue* saa[2] = {&sa[0], &sa[1]}; gs(p, p, &rr, 2, saa); }
            Log("AT: wpndmg item %d (inst %d) -> phys=%.2f en=%.2f reach=%.1f", id, fi.inst,
                (rp.kind & 0xFFFFFF) == VALUE_REAL ? rp.real : -1.0,
                (re.kind & 0xFFFFFF) == VALUE_REAL ? re.real : -1.0,
                (rr.kind & 0xFFFFFF) == VALUE_REAL ? rr.real : -1.0);
            FreeValue(&rp); FreeValue(&re); FreeValue(&rr); }
        else Log("AT: wpndmg item %d: no item instance found", id); }
    else if (c == "kitlog") { extern void KitDebugLog(); KitDebugLog(); }
    else if (c == "kittog") { extern bool KitToggle(int); Log("AT: kit toggle %s -> %d", arg, KitToggle(atoi(arg)) ? 1 : 0); }
    else if (c == "spirestart") { extern void SpireStartNewRun(void*, bool); SpireStartNewRun(PlayerInst(), true); }
    else if (c == "spirenode") { int r = 0, cl = 0; sscanf(arg, "%d %d", &r, &cl); extern void SpireEnterNode(int, int); SpireEnterNode(r, cl); }
    else if (c == "spirearena") { int nt = 0, bm = 0; sscanf(arg, "%d %d", &nt, &bm); g_spire.active = true; g_spire.biome = bm; if (g_spire.act <= 0) g_spire.act = 1; SpireArenaBuild(PlayerInst(), nt, bm, g_spire.act, 0); }
    else if (c == "spireclear") { extern void SpireArenaClearEnemiesForTest(); SpireArenaClearEnemiesForTest(); }
    else if (c == "spirerelic") { int id = 0, cnt = 1; sscanf(arg, "%d %d", &id, &cnt); extern void SpireRelicGrant(int, int); SpireRelicGrant(id, cnt); }
    else if (c == "spirephase") { int ph = atoi(arg); extern void SpireEventOpen(); extern void SpireCampfireOpen(); extern void SpireShopOpen(); extern void SpireForgeOpen(); extern void SpireRelicOpenDraft(int, int, int);
        if (ph == 4) { g_spire.phase = SP_ARENA_CLEAR; if (RValue* pv = GlobalSlot(151)) { pv->kind = VALUE_REAL; pv->real = 0; } }
        else if (ph == 5) SpireRelicOpenDraft(2, 4, 1);
        else if (ph == 6) SpireEventOpen();
        else if (ph == 7) SpireCampfireOpen();
        else if (ph == 8) SpireShopOpen();
        else if (ph == 9) SpireForgeOpen(); }
    else if (c == "spirelog") { extern int SpireArenaAliveCount(); extern int SpireStationsCount(); extern void SpireLogRecords(); Log("AT: spire alive=%d stations=%d phase=%d", SpireArenaAliveCount(), SpireStationsCount(), g_spire.phase); SpireLogRecords(); }
    else if (c == "curse") { extern void MagicDebugCurse(double); MagicDebugCurse(atof(arg)); }   // curse <points>: feed (or drain) the curse gauge
    else if (c == "mark") Log("AT: MARK %s", arg);
    else if (c == "timeout") s_timeoutSec = atoi(arg);
    else if (c == "quit") Quit("quit command");
    else Log("AT: unknown command '%s'", line.c_str());
}

// dmgtest: how the player's INT / ENG change what Damage() deals (raw amount 10, direct-hit arguments)
static void DmgTest() {
    extern void* DebugSpawnRat();
    static GmlScript dmg = (GmlScript)FindScript("gml_Script_Damage");
    void* p = PlayerInst(); void* rat = DebugSpawnRat();
    if (!p || !rat || !dmg) { Log("AT: dmgtest aborted"); return; }
    RValue* hp = InstVar(rat, 861); RValue* hpm = InstVar(rat, 862);
    RValue* vi = InstVar(p, 944); RValue* ve = InstVar(p, 710); RValue* ci = InstVar(p, 471); RValue* ce = InstVar(p, 470);
    double i0 = vi ? vi->real : -1, e0 = ve ? ve->real : -1;
    const int sets[][2] = {{0, 5}, {2, 5}, {5, 5}, {10, 5}, {20, 5}, {40, 5}, {5, 0}, {5, 20}, {5, 40}};
    for (int type : {0, 5}) for (auto& st : sets) {
        if (vi) { vi->kind = VALUE_REAL; vi->real = st[0]; } if (ve) { ve->kind = VALUE_REAL; ve->real = st[1]; }
        if (ci) { ci->kind = VALUE_REAL; ci->real = 0; } if (ce) { ce->kind = VALUE_REAL; ce->real = 0; }
        hp->kind = hpm->kind = VALUE_REAL; hp->real = hpm->real = 100000;
        RValue a[7] = {}, res = {};
        a[0].real = InstId(p); a[1].real = InstId(rat); a[2].real = 10; a[3].real = type; a[5].real = 0; a[6].real = 0;
        for (int k = 0; k < 7; k++) a[k].kind = VALUE_REAL;
        static int n; char sb[16]; snprintf(sb, sizeof sb, "%d", 900000 + n++); SetStr(&a[4], sb);
        RValue* args[7] = {&a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6]};
        dmg(p, p, &res, 7, args);
        Log("AT: DMGTEST type %d INT %d ENG %d -> dealt %.2f", type, st[0], st[1], 100000 - hp->real);
    }
    if (vi) vi->real = i0; if (ve) ve->real = e0;
    hp->real = 1;
}
void AutotestTick(void* self, bool inGame) { Step(self, inGame); }
// menuvar state declared near the top;   // "menuvar <slot> <value> <frames>": force a Menu variable
static void __cdecl h_MenuStep(void* self, void* other) {
    for (int i = 0; i < s_mvN; i++) if (s_mvFrames[i] > 0 && self) {
        RValue* v = InstVar(self, s_mvSlot[i]);
        if (v) { if (s_mvFrames[i] % 30 == 0) Log("AT: menuvar %d was kind %d %g", s_mvSlot[i], v->kind & 0xFFFFFF, (v->kind & 0xFFFFFF) == VALUE_REAL ? v->real : 0.0); v->kind = VALUE_REAL; v->real = s_mvVal[i]; }
        s_mvFrames[i]--;
    }
    if (self) for (int i = 0; i < s_mvLogN; i++) {
        static double last[8] = {-1e9, -1e9, -1e9, -1e9, -1e9, -1e9, -1e9, -1e9};
        RValue* v = InstVar(self, s_mvLog[i]); double d = v && (v->kind & 0xFFFFFF) == VALUE_REAL ? v->real : -1e8;
        if (d != last[i]) { Log("AT: menu var %d = %g", s_mvLog[i], d); last[i] = d; }
    }
    o_MenuStep(self, other); Step(self, false);
}

// keep the game window out of the way: off-screen, never activated
// "click x y" (GUI coordinates, 1280x720): the cursor is faked through GetCursorPos (the window is off-screen),
// then button messages are posted to the window

typedef BOOL (WINAPI* GetCursorPosFn)(LPPOINT);
static GetCursorPosFn o_GetCursorPos;
static BOOL WINAPI h_GetCursorPos(LPPOINT pt) {
    if (s_fakeX >= 0 && s_gameWnd && pt) { POINT c = {s_fakeX, s_fakeY}; ClientToScreen(s_gameWnd, &c); *pt = c; return TRUE; }
    return o_GetCursorPos(pt);
}
static void ClickStep() {
    if (s_keyUpIn > 0 && --s_keyUpIn == 0 && s_gameWnd) PostMessageA(s_gameWnd, WM_KEYUP, s_keyUp, 0xC0000001);
    if (!s_clickPhase || !s_gameWnd) return;
    LPARAM lp = MAKELPARAM(s_fakeX, s_fakeY);
    if (s_clickPhase == 1 || s_clickPhase >= 11) PostMessageA(s_gameWnd, WM_MOUSEMOVE, 0, lp);
    if (s_clickPhase >= 11) { if (s_clickPhase == 14 && s_hoverFrames > 0) { s_hoverFrames--; return; } if (++s_clickPhase > 14) s_clickPhase = 0; return; }   // hover: a few moves, no click
    if (s_clickPhase == 3) PostMessageA(s_gameWnd, s_rbtn ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, s_rbtn ? MK_RBUTTON : MK_LBUTTON, lp);
    if (s_clickPhase == 6 && s_holdFrames > 0 && s_dragX >= 0 && s_holdFrames < 15) { s_fakeX += (s_dragX - s_fakeX) / 2; s_fakeY += (s_dragY - s_fakeY) / 2; if (s_holdFrames == 1) { s_fakeX = s_dragX; s_fakeY = s_dragY; s_dragX = -1; } lp = MAKELPARAM(s_fakeX, s_fakeY); }
    if (s_clickPhase == 6 && s_holdFrames > 0) { s_holdFrames--; PostMessageA(s_gameWnd, WM_MOUSEMOVE, MK_LBUTTON, lp); return; }   // "hold": keep the button down
    if (s_clickPhase == 6) { PostMessageA(s_gameWnd, s_rbtn ? WM_RBUTTONUP : WM_LBUTTONUP, 0, lp); if (s_rbtn) s_rbtn = false; }
    if (++s_clickPhase > 10) s_clickPhase = 0;
}
static BOOL CALLBACK BiggestWindow(HWND h, LPARAM l) {
    auto* c = (FindCtx*)l; DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid != c->pid) return TRUE;
    RECT r; GetClientRect(h, &r); char cls[64] = {}; GetClassNameA(h, cls, sizeof cls);
    Log("AT: window class %s client %ldx%ld visible %d", cls, r.right, r.bottom, IsWindowVisible(h));
    RECT b = {}; if (c->w) GetClientRect(c->w, &b);
    if (r.right * r.bottom > b.right * b.bottom) c->w = h;
    return TRUE;
}
static void StartClick(int gx, int gy) {
    { FindCtx ctx = {GetCurrentProcessId(), nullptr}; EnumWindows(BiggestWindow, (LPARAM)&ctx); if (ctx.w) s_gameWnd = ctx.w; }
    if (!s_gameWnd) { Log("AT: click: no window"); return; }
    if (!o_GetCursorPos) { void* t = (void*)GetProcAddress(GetModuleHandleA("user32.dll"), "GetCursorPos");
        if (!t || MH_CreateHook(t, (void*)h_GetCursorPos, (void**)&o_GetCursorPos) != MH_OK || MH_EnableHook(t) != MH_OK) Log("AT: cursor hook failed"); }
    if (IsIconic(s_gameWnd)) {   // a minimized window has no client area: restore it off-screen, unfocused
        ShowWindow(s_gameWnd, SW_SHOWNOACTIVATE);
        SetWindowPos(s_gameWnd, HWND_BOTTOM, -4000, -4000, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    }
    RECT r; GetClientRect(s_gameWnd, &r);
    if (r.right < 100) { r.right = 1280; r.bottom = 720; }
    s_fakeX = gx * (r.right - r.left) / 1280; s_fakeY = gy * (r.bottom - r.top) / 720; s_clickPhase = 1;
    Log("AT: click %d,%d -> client %d,%d (client %ldx%ld)", gx, gy, s_fakeX, s_fakeY, r.right - r.left, r.bottom - r.top);
}
static BOOL CALLBACK FindOurWindow(HWND h, LPARAM l) {
    auto* c = (FindCtx*)l; DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid == c->pid && IsWindowVisible(h)) { c->w = h; return FALSE; }
    return TRUE;
}
// error dialogs (GML runtime errors) block the game: log their text
static BOOL CALLBACK LogChild(HWND h, LPARAM) {
    static char t[16384]; t[0] = 0; char c[64] = {}; GetClassNameA(h, c, sizeof c);
    DWORD_PTR n = 0; SendMessageTimeoutA(h, WM_GETTEXT, sizeof t, (LPARAM)t, SMTO_ABORTIFHUNG, 500, &n);
    if (!t[0] && !_stricmp(c, "ListBox")) {
        int cnt = (int)SendMessageA(h, LB_GETCOUNT, 0, 0);
        for (int i = 0; i < cnt && i < 60; i++) { char line[1024] = {}; SendMessageA(h, LB_GETTEXT, i, (LPARAM)line); Log("AT:   [%s] %s", c, line); }
    }
    if (!t[0]) {
        static wchar_t w[16384]; w[0] = 0; DWORD_PTR m = 0;
        int len = (int)SendMessageW(h, WM_GETTEXTLENGTH, 0, 0);
        SendMessageTimeoutW(h, WM_GETTEXT, 16384, (LPARAM)w, SMTO_ABORTIFHUNG, 500, &m);
        WideCharToMultiByte(CP_UTF8, 0, w, -1, t, sizeof t, nullptr, nullptr);
        if (!t[0] && len > 0) Log("AT:   [%s] (%d chars unreadable)", c, len);
    }
    if (t[0]) Log("AT:   [%s] %s", c, t);
    return TRUE;
}
static BOOL CALLBACK LogDialogs(HWND h, LPARAM l) {
    DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid != (DWORD)l || !IsWindowVisible(h)) return TRUE;
    char t[512] = {}, c[128] = {}; GetWindowTextA(h, t, sizeof t); GetClassNameA(h, c, sizeof c);
    Log("AT: window '%s' class %s", t, c);
    EnumChildWindows(h, LogChild, 0);
    return TRUE;
}
static DWORD WINAPI WindowMover(void*) {
    for (int i = 0; i < 120; i++) {
        FindCtx ctx = {GetCurrentProcessId(), nullptr};
        EnumWindows(FindOurWindow, (LPARAM)&ctx);
        if (ctx.w) {
            s_gameWnd = ctx.w;
            RECT r; GetWindowRect(ctx.w, &r);
            if (r.left > -3000) SetWindowPos(ctx.w, HWND_BOTTOM, -4000, -4000, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
        }
        Sleep(250);
    }
    for (;;) {   // watchdog: the timeout must hold even if the game stops stepping
        if ((int)(GetTickCount() - s_start) > s_timeoutSec * 1000) {
            EnumWindows(LogDialogs, (LPARAM)GetCurrentProcessId());
            // the game stopped stepping: keep a dump of every thread's stack for analysis
            std::string df = g_modDir + "hang.dmp";
            HANDLE h = CreateFileA(df.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE) { MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), h, MiniDumpNormal, nullptr, nullptr, nullptr); CloseHandle(h); Log("AT: hang dump -> %s", df.c_str()); }
            Quit("timeout (watchdog)");
        }
        Sleep(500);
    }
}

// GML runtime errors: YYError formats the message and passes it to ShowError(msg, flag), which opens the
// "Code Error" dialog. We log the message; in an autotest run the dialog is skipped (it would block).
extern void* g_lastSpeedSelf;
typedef void (__cdecl* ShowErrorFn)(const char* msg, int flag);
static ShowErrorFn o_ShowError;
static void __cdecl h_ShowError(const char* msg, int flag) {
    Log("GML ERROR: %s", msg ? msg : "(null)");
    { extern void TraceDump(); TraceDump(); }
    if (g_lastSpeedSelf) { RValue* f = InstVar(g_lastSpeedSelf, 778); char* c = (char*)g_lastSpeedSelf;
        Log("GML ERROR in GetSpeed: self id %d, +7C %d, +80 %d, +84 %d, Follow kind %d val %g", *(int*)(c + 0x78), *(int*)(c + 0x7C), *(int*)(c + 0x80), *(int*)(c + 0x84), f ? f->kind & 0xFFFFFF : -1, f ? f->real : -1.0); }
    {   // raw return addresses (exe RVAs) for offline symbolisation; scan the stack for exe code pointers
        char b[1024]; int m = snprintf(b, sizeof b, "GML ERROR stack:");
        uintptr_t* sp = (uintptr_t*)__builtin_frame_address(0); int n = 0;
        Log("GML ERROR base %p sp %p first %p", (void*)g_base, sp, (void*)sp[0]);
        for (int i = 0; i < 4000 && n < 40 && m < 980; i++) {
            uintptr_t v = sp[i];
            if (v > g_base + 0x1000 && v < g_base + 0xD80000) { m += snprintf(b + m, sizeof b - m, " %x", (unsigned)(v - g_base + 0x400000)); n++; }
        }
        Log("%s", b);
    }
    if (s_active) return;
    o_ShowError(msg, flag);
}
static GmlScript o_GetSpeed; void* g_lastSpeedSelf;
static RValue* __cdecl h_GetSpeed(void* self, void* other, RValue* res, int argc, RValue** args) {
    g_lastSpeedSelf = self; RValue* r = o_GetSpeed(self, other, res, argc, args); g_lastSpeedSelf = nullptr;
    static int logs;
    if (r && (r->kind & 0xFFFFFF) != VALUE_REAL && logs++ < 10 && self) {
        char* c = (char*)self; RValue* f = InstVar(self, 778);
        int fk = f ? f->kind & 0xFFFFFF : -1; double fv = f ? f->real : -1;
        RValue* ptf = InstVar(self, 0x4ba);
        Log("GETSPEED unset: self id %d obj %d, Follow kind %d val %g, own PTF kind %d, result kind %d", *(int*)(c + 0x78), *(int*)(c + 0x7C), fk, fv,
            ptf ? ptf->kind & 0xFFFFFF : -1, r->kind & 0xFFFFFF);
    }
    return r;
}
// debug: the HUD instance (its LearningClass variable opens the class tree)
typedef void (__cdecl* HudEvFn)(void* self, void* other);
static HudEvFn o_HudDraw; void* g_hudInst;
static DWORD s_hudSeen;
static int s_hudId; bool g_hudHooked;
static void __cdecl h_HudDraw(void* self, void* other) { g_hudInst = self; s_hudId = self ? *(int*)((char*)self + 0x78) : 0; s_hudSeen = GetTickCount(); o_HudDraw(self, other); }
// the HUD instance if its Draw ran in the last 200 ms AND it still exists: on death / give-up / leaving a run the HUD
// is destroyed while the pointer is still "fresh", and reading a variable of a freed instance aborts the runner
void* HudInst() {
    if (!g_hudInst || GetTickCount() - s_hudSeen >= 200) return nullptr;
    extern void* FindInstance(int id);
    if (FindInstance(s_hudId) != g_hudInst) { g_hudInst = nullptr; return nullptr; }
    return g_hudInst;
}
void ErrorHookInit() {
    if (g_debugMode) { void* g = FindScript("gml_Script_GetSpeed"); if (g && MH_CreateHook(g, (void*)h_GetSpeed, (void**)&o_GetSpeed) == MH_OK) MH_EnableHook(g); }
    // push -1; push <SEH handler (relocated)>; mov eax, fs:[0]
    void* t = (void*)(g_base + 0xB89130); const unsigned char* b = (const unsigned char*)t;
    if (!(b[0] == 0x6a && b[1] == 0xff && b[2] == 0x68 && b[7] == 0x64 && b[8] == 0xa1) || MH_CreateHook(t, (void*)h_ShowError, (void**)&o_ShowError) != MH_OK || MH_EnableHook(t) != MH_OK) { Log("error hook unavailable"); return; }
    Log("GML error messages are logged");
}
// HUD instance (also used by the corruption gauge): hooked in every mode
void HudHookInit() {
    static bool done; if (done) return; done = true;
    void* h = FindScript("gml_Object_HUD_Draw_73");
    if (h && MH_CreateHook(h, (void*)h_HudDraw, (void**)&o_HudDraw) == MH_OK && MH_EnableHook(h) == MH_OK) { g_hudHooked = true; Log("HUD hook ok"); } else Log("HUD hook failed");
}
typedef HWND (WINAPI* GetFgFn)();
static GetFgFn o_GetFg;
static HWND WINAPI h_GetFg() { HWND w = o_GetFg(); return w ? w : GetDesktopWindow(); }
void AutotestInit() {
    FILE* f = fopen((g_modDir + "autotest.txt").c_str(), "rb");
    if (!f) return;
    // OpenAL DirectSound calls SetCooperativeLevel(GetForegroundWindow(), DSSCL_PRIORITY) and crashes on NULL
    // when no window is focused (locked screen / minimized autotest): fall back to the desktop window.
    if (HMODULE u32 = GetModuleHandleA("user32.dll")) {
        void* fn = (void*)GetProcAddress(u32, "GetForegroundWindow");
        if (fn && MH_CreateHook(fn, (void*)h_GetFg, (void**)&o_GetFg) == MH_OK) MH_EnableHook(fn);
    }
    char buf[512];
    while (fgets(buf, sizeof buf, f)) {
        std::string l = buf;
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
        size_t b = l.find_first_not_of(" \t");
        if (b == std::string::npos || l[b] == '#') continue;
        s_lines.push_back(l.substr(b));
    }
    fclose(f);
    s_loadGame = (GmlScript)FindScript("gml_Script_LoadGame");
    void* t = FindScript("gml_Object_Menu_Step_0");
    if (!t || MH_CreateHook(t, (void*)h_MenuStep, (void**)&o_MenuStep) != MH_OK || MH_EnableHook(t) != MH_OK) {
        Log("AT: menu hook failed -> autotest off"); return;
    }
    s_start = GetTickCount();
    s_active = true;
    CreateThread(nullptr, 0, WindowMover, nullptr, 0, nullptr);
    Log("AT: autotest on, %u commands", (unsigned)s_lines.size());
}
