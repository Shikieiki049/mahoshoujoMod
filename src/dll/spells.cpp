// DredMod: per-character rework of the magical-girl spells (on top of the vanilla incantation each one is based on).
//  - every mod spell tints what it creates with its character's colour (Nanoha keeps her own sprites)
//  - multi-cast: Madoka's arrows (rank 2), Fate's Photon Lancer (Phalanx Shift); Homura's bombs stay single by default
//  - Madoka's Law of Cycles also purifies: Witch / Half-Witch grief is suspended for a while
// Counts and durations come from DredMod\config.ini; bad values fall back to the defaults below.
#include "gml.h"
#include <windows.h>
#include <string>
#include <stdlib.h>

extern std::string g_modDir;

// GameMaker colours are 0xBBGGRR
enum : int {
    TINT_NONE = -1,
    TINT_MAGICAL = 0xC8F0FF,   // soft gold-white
    TINT_MADOKA = 0xC08CFF,    // pink
    TINT_HOMURA = 0xE66EA0,    // violet
    TINT_FATE = 0x46D7FF,      // gold
    TINT_WITCH = 0x8C3CAA,     // bruised magenta
    TINT_HALFWITCH = 0x82AA6E, // murky green
};
struct Spell { int id; int tint; const char* sect; int casts1, casts2; };
static Spell kSpells[] = {
    {303, TINT_MAGICAL, nullptr, 1, 1}, {304, TINT_MAGICAL, nullptr, 1, 1}, {305, TINT_MAGICAL, nullptr, 1, 1},
    {194, TINT_NONE, nullptr, 1, 1}, {195, TINT_NONE, nullptr, 1, 1}, {196, TINT_NONE, nullptr, 1, 1},
    {306, TINT_MADOKA, "MadokaArrow", 1, 2}, {307, TINT_MADOKA, nullptr, 1, 1}, {308, TINT_MADOKA, nullptr, 1, 1},
    {309, TINT_HOMURA, nullptr, 1, 1}, {310, TINT_HOMURA, "HomuraBomb", 1, 1}, {311, TINT_HOMURA, nullptr, 1, 1},
    {312, TINT_FATE, "FateLancer", 2, 3}, {313, TINT_FATE, nullptr, 1, 1}, {314, TINT_FATE, nullptr, 1, 1},
    {315, TINT_WITCH, nullptr, 1, 1}, {316, TINT_WITCH, nullptr, 1, 1}, {317, TINT_WITCH, nullptr, 1, 1},
    {318, TINT_HALFWITCH, nullptr, 1, 1}, {319, TINT_HALFWITCH, nullptr, 1, 1}, {320, TINT_HALFWITCH, nullptr, 1, 1},
    {322, 0xB4DCFF, nullptr, 1, 1},   // Arrow of Salvation: warm gold-white
    {331, 0x2828A0, nullptr, 1, 1},   // Guillotine Rail: dark red
};
enum { AB_LAW = 321 };   // Ultimate Madoka's Law of Cycles (custom spell, mgspells.cpp calls OnSpellCast)
static int s_purifySec = 30;
static int s_purifyFrames;   // counted down in the player's Step, so pausing does not eat it

static const Spell* Find(int id) {
    for (auto& s : kSpells) if (s.id == id) return &s;
    return nullptr;
}
static int Clamp(int v, int lo, int hi, int def) { return (v < lo || v > hi) ? def : v; }

void LoadSpellConfig() {
    std::string ini = g_modDir + "config.ini";
    for (auto& s : kSpells) {
        if (!s.sect) continue;
        int d1 = s.casts1, d2 = s.casts2;
        s.casts1 = Clamp(GetPrivateProfileIntA(s.sect, "CastsRank1", d1, ini.c_str()), 1, 8, d1);
        s.casts2 = Clamp(GetPrivateProfileIntA(s.sect, "CastsRank2", d2, ini.c_str()), 1, 8, d2);
    }
    s_purifySec = Clamp(GetPrivateProfileIntA("LawOfCycles", "PurifySeconds", 30, ini.c_str()), 0, 600, 30);
}

int SpellCasts(int id, int rank) {
    const Spell* s = Find(id);
    if (!s) return 1;
    return rank >= 2 ? s->casts2 : s->casts1;
}
int SpellTint(int id) { const Spell* s = Find(id); return s ? s->tint : TINT_NONE; }

// ---- witch / half-witch versions of the magical-girl spells ----
// While transformed, a spell gets extra casts, may run a different vanilla incantation instead of its own
// ("swap") and/or an additional one ("extra"), and is drawn in its witch colour. Half-witch: about half.
struct FormDef { int id; int witchCasts; const char* swap; const char* extra; int witchTint; };
enum : int {
    W_GREY = 0x404048, W_NANOHA = 0x3828B0, W_MADOKA = 0x501838, W_HOMURA = 0x582050, W_FATE = 0x2060A0,
};
static const FormDef kForms[] = {   // only the vanilla-based spells (the custom ones handle the forms themselves)
    {194, 1, nullptr, nullptr, W_NANOHA},                            // Divine Shooter: double spheres
    {195, 0, nullptr, nullptr, W_NANOHA},                            // Divine Buster -> three dark beams (main.cpp)
    {196, 0, nullptr, nullptr, W_NANOHA},                            // Starlight Breaker: dark
    {306, 2, nullptr, nullptr, W_MADOKA},                            // Arrows: +2 volleys
    {307, 0, "Incantation_SoulStealer", nullptr, W_MADOKA},          // Light of Hope -> drains a soul
    {312, 2, nullptr, nullptr, W_FATE},                              // Photon Lancer: +2 bolts
    {313, 0, nullptr, "Incantation_Spark", W_FATE},                  // Sonic Move leaves lightning behind
    {322, 0, nullptr, nullptr, W_MADOKA},
    {331, 1, nullptr, nullptr, W_HOMURA},                            // Guillotine Rail: a second rail
};
static const FormDef* FindForm(int id) { for (auto& f : kForms) if (f.id == id) return &f; return nullptr; }
static int MixBGR(int a, int b) {
    return (((a & 0xFF) + (b & 0xFF)) / 2) | (((((a >> 8) & 0xFF) + ((b >> 8) & 0xFF)) / 2) << 8) | (((((a >> 16) & 0xFF) + ((b >> 16) & 0xFF)) / 2) << 16);
}
// form: 0 none, 1 witch, 2 half-witch
int SpellFormCasts(int id, int form) {
    const FormDef* f = FindForm(id);
    if (!f || !form) return 0;
    return form == 1 ? f->witchCasts : (f->witchCasts + 1) / 2;
}
const char* SpellFormSwap(int id, int form) { const FormDef* f = FindForm(id); return f && form == 1 ? f->swap : nullptr; }
const char* SpellFormExtra(int id, int form) { const FormDef* f = FindForm(id); return f && form == 1 ? f->extra : nullptr; }
int SpellFormTint(int id, int form) {
    const FormDef* f = FindForm(id);
    if (!f || !form) return -2;   // -2: no override
    if (form == 1) return f->witchTint;
    int base = SpellTint(id);
    return MixBGR(base < 0 ? 0xFFFFFF : base, f->witchTint);
}

// ---- rank-2 bonus: a second vanilla incantation cast right after the spell (normal form too) ----
struct RankBonus { int id; const char* script; bool onSelf; };
static const RankBonus kRankBonus[] = {
    {313, "Incantation_Spark", false},          // Sonic Move II: a lightning strike at the end of the dash
};
const char* SpellRankBonus(int id, int rank, bool* onSelf) {
    if (rank < 2) return nullptr;
    for (auto& b : kRankBonus) if (b.id == id) { if (onSelf) *onSelf = b.onSelf; return b.script; }
    return nullptr;
}
void OnSpellCast(int id) {
    if (id == AB_LAW && s_purifySec > 0) {
        s_purifyFrames = s_purifySec * 60;
        DLog("SPELL: Law of Cycles -> grief purified for %d s", s_purifySec);
        extern void MagicOnLawOfCycles(); MagicOnLawOfCycles();
    }
}
bool GriefPurified() { return s_purifyFrames > 0; }
void SpellsPlayerStep() { if (s_purifyFrames > 0 && --s_purifyFrames == 0) DLog("SPELL: purification ended"); }
