// DredMod: race tokens are kept safe (vanilla bug fix, every class).
// Vanilla keeps the tokens in global.RaceTokens (settings.ini: debug.force_crash and gameplay.debug, read
// back as the larger of the two) and the tokens earned in the current run in global.CoinsCollected (every 3
// levels / every 4 floors). The run's tokens are only added and written in ConvertToMenu (death, victory,
// give up). Two ways to lose them:
//  - the run is never finished: New Game deletes the save, and its pending tokens with it;
//  - the run save stores every global, RaceTokens included, so loading it puts back the count of the
//    moment it was saved, and the next settings write (game exit) makes that old count permanent.
// Fix: tokens are banked the moment they are earned (RaceTokens += new coins, settings.ini written at once),
// the count already banked for this run is kept next to the save (dredmod.ini [Tokens] Banked) so a
// continued run does not bank it twice, ConvertToMenu adds only what is not banked yet, and LoadGame keeps
// the current RaceTokens instead of the save's copy.
#include "gml.h"
#include "MinHook.h"
#include <windows.h>
#include <stdio.h>
#include <string>

RValue* GlobalSlot(int slot);
void* PlayerInst();
enum { G_COINS = 44, G_TOKENS = 162 };
static double s_banked;      // coins of the current run already in RaceTokens
static GmlScript o_ConvertToMenu;

static bool GetG(int slot, double* v) {
    RValue* r = GlobalSlot(slot);
    if (!r || (r->kind & 0xFFFFFF) != VALUE_REAL) return false;
    *v = r->real; return true;
}
static void SetG(int slot, double v) { RValue* r = GlobalSlot(slot); if (r && (r->kind & 0xFFFFFF) == VALUE_REAL) r->real = v; }

static std::string SaveDir() { char la[MAX_PATH] = {}; GetEnvironmentVariableA("LOCALAPPDATA", la, MAX_PATH); return std::string(la) + "\\Dredgers\\"; }
// the same two keys (and format) the game writes; the game reads back the larger of the two
static double s_iniTok = -1;     // tokens in settings.ini (-1: no file / not read yet)
static double ReadIniTokens() {
    std::string f = SaveDir() + "settings.ini";
    if (GetFileAttributesA(f.c_str()) == INVALID_FILE_ATTRIBUTES) return -1;
    char a[48] = {}, c[48] = {};
    GetPrivateProfileStringA("debug", "force_crash", "0", a, sizeof a, f.c_str());
    GetPrivateProfileStringA("gameplay", "debug", "0", c, sizeof c, f.c_str());
    double x = atof(a[0] == '"' ? a + 1 : a), y = atof(c[0] == '"' ? c + 1 : c);
    return x > y ? x : y;
}
static void WriteTokens(double t) {
    std::string f = SaveDir() + "settings.ini";
    if (GetFileAttributesA(f.c_str()) == INVALID_FILE_ATTRIBUTES) return;   // never create it: the game owns it
    char b[48]; snprintf(b, sizeof b, "\"%.6f\"", t);
    BOOL a = WritePrivateProfileStringA("debug", "force_crash", b, f.c_str());
    BOOL c = WritePrivateProfileStringA("gameplay", "debug", b, f.c_str());
    s_iniTok = t;
    Log("TOKENS: %g written to settings.ini (%s)", t, a && c ? "ok" : "FAILED");
}

// LoadGame only starts the load: the save's globals (its old RaceTokens and its CoinsCollected) arrive a few
// frames later, together with the player. Until then nothing is banked.
static bool s_loadPending;
static double s_loadBanked;
static bool s_inRun;
void TokensAfterLoad(const char* sideIni) {
    char b[32] = "0";
    if (sideIni) GetPrivateProfileStringA("Tokens", "Banked", "0", b, sizeof b, sideIni);
    s_loadBanked = atof(b); s_loadPending = true; s_inRun = false;
    Log("TOKENS: loading a run (%g of its tokens already banked)", s_loadBanked);
}
void TokensSave(const char* sideIni) {
    char b[32]; snprintf(b, sizeof b, "%g", s_banked);
    WritePrivateProfileStringA("Tokens", "Banked", b, sideIni);
}

// every frame (in a run or in the menu)
void TokensTick() {
    if (!o_ConvertToMenu) return;   // without the run-end fix banking would count twice
    double coins, tok;
    if (!GetG(G_COINS, &coins) || !GetG(G_TOKENS, &tok)) return;
    if (!PlayerInst()) { s_inRun = false; if (!s_loadPending && coins < s_banked) s_banked = coins; return; }
    if (!s_inRun) {   // entering a run (new, continued or the next floor): settings.ini has the real count
        s_inRun = true;
        s_iniTok = ReadIniTokens();
        if (s_loadPending) {
            s_loadPending = false;
            s_banked = s_loadBanked < coins ? s_loadBanked : coins;
            Log("TOKENS: run loaded: %g earned, %g already banked, save had %g tokens, settings.ini %g", coins, s_banked, tok, s_iniTok);
        } else if (coins < s_banked) s_banked = coins;   // a new run reset the coins
    }
    if (s_iniTok >= 0 && tok != s_iniTok) {   // the save's old copy (no tokens are spent during a run)
        Log("TOKENS: RaceTokens %g -> %g (settings.ini)", tok, s_iniTok);
        tok = s_iniTok; SetG(G_TOKENS, tok);
    }
    if (coins <= s_banked) return;
    double d = coins - s_banked;
    s_banked = coins;
    SetG(G_TOKENS, tok + d);
    Log("TOKENS: +%g earned this run (run total %g) -> %g tokens", d, coins, tok + d);
    WriteTokens(tok + d);
}

// ConvertToMenu adds CoinsCollected to RaceTokens: take back the part already banked

static RValue* __cdecl h_ConvertToMenu(void* self, void* other, RValue* res, int argc, RValue** args) {
    TokensTick();
    double t0 = 0, coins = 0; bool ok = GetG(G_TOKENS, &t0) && GetG(G_COINS, &coins);
    RValue* r = o_ConvertToMenu(self, other, res, argc, args);
    double t1;
    if (ok && GetG(G_TOKENS, &t1)) {
        double added = t1 - t0, back = added < s_banked ? (added > 0 ? added : 0) : s_banked;
        if (back > 0) { SetG(G_TOKENS, t1 - back); WriteTokens(t1 - back); }
        Log("TOKENS: run end: %g earned, game added %g, %g were banked -> %g tokens", coins, added, s_banked, t1 - back);
    }
    s_banked = 0;
    { double c; if (GetG(G_COINS, &c)) s_banked = c; }   // coins still showing on the end screen are counted already
    return r;
}

void TokensInit() {
    void* t = FindScript("gml_Script_ConvertToMenu");
    if (t && MH_CreateHook(t, (void*)h_ConvertToMenu, (void**)&o_ConvertToMenu) == MH_OK && MH_EnableHook(t) == MH_OK) Log("TOKENS: ready");
    else { Log("TOKENS: ConvertToMenu hook failed -> tokens stay vanilla"); o_ConvertToMenu = nullptr; }
}
bool TokensReady() { return o_ConvertToMenu != nullptr; }
