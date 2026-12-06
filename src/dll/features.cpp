// DredMod content: Magical Girl class tree (Magical Girl -> Nanoha/Madoka/Homura/Fate -> Witch | Half-Witch).
// Data-driven injection into the game's own class/ability tables right after InitClasses.
#include "gml.h"
#include <windows.h>
#include <stdio.h>
#include <string>
#include <map>

enum { G_ABIL = 20, G_CLASS = 35 };
extern std::string g_modDir;  // ...\DredMod\

// ---- ids: placeholders ("UninitialisedStringID") after InitClasses/InitAbilities ----
// class ids >= 108 and ability ids >= 303 only exist when caps.cpp raised the loop caps.
enum {
    C_MAGICALGIRL = 63, C_NANOHA = 112, C_MADOKA = 113, C_HOMURA = 108, C_FATE = 109,   // 0..55 are races/creatures: EligableForClass treats them as such
    C_WITCH = 110, C_HALFWITCH = 111,
    C_ULTMADOKA = 115, C_DEVILHOMURA = 116, C_KRIEMHILD = 117, C_HOMULILLY = 118, C_EXCEED = 114, C_SONIC = 119,   // 33 = permanent-witch race (magic.cpp)
    C_SAYAKA = 132, C_OKTAVIA = 133, C_ENVOYSAYAKA = 134,
    AB_SHOOTER = 194, AB_BUSTER = 195, AB_PROTECTION = 196,
};
static bool s_active[256];
static unsigned char s_modAbil[512];
bool IsNanohaAbility(int id) { return (id == AB_SHOOTER || id == AB_BUSTER || id == AB_PROTECTION) && s_active[C_NANOHA]; }
bool IsModAbility(int id) { return id >= 0 && id < 512 && s_modAbil[id]; }
int MgStartEng() { return GetPrivateProfileIntA("MagicalGirl", "StartENG", 3, (g_modDir + "config.ini").c_str()); }
int NanohaClassId() { return s_active[C_MAGICALGIRL] ? C_MAGICALGIRL : -1; }   // start class (SetUp_Caster swap)
bool ModClassActive(int id) { return id >= 0 && id < 256 && s_active[id]; }
int WitchClassId() { return s_active[C_WITCH] ? C_WITCH : -1; }
int HalfWitchClassId() { return s_active[C_HALFWITCH] ? C_HALFWITCH : -1; }
// v3+ advanced & branch classes: 0..3 UltMadoka/DevilHomura/Kriemhild/Homulilly, 4..7 Nanoha..Fate, 8..9 Exceed/Sonic, 10..12 Sayaka/Oktavia/EnvoySayaka
int ModClassId(int which) {
    static const int ids[] = {C_ULTMADOKA, C_DEVILHOMURA, C_KRIEMHILD, C_HOMULILLY, C_NANOHA, C_MADOKA, C_HOMURA, C_FATE, C_EXCEED, C_SONIC, C_SAYAKA, C_OKTAVIA, C_ENVOYSAYAKA};
    return which >= 0 && which < 13 && s_active[ids[which]] ? ids[which] : -1;
}
bool IsMagicalGirlBranch(int id) { return (id == C_NANOHA || id == C_MADOKA || id == C_HOMURA || id == C_FATE || id == C_SAYAKA) && s_active[id]; }
static std::map<std::string, int> s_spr;
int NanohaSprite(const char* n) { auto it = s_spr.find(n); return it == s_spr.end() ? -1 : it->second; }
static int Spr(const char* n, int def) { auto it = s_spr.find(n); return it == s_spr.end() ? def : it->second; }
static void LoadSpriteIds() {
    FILE* f = fopen((g_modDir + "sprite_ids.txt").c_str(), "r");
    if (!f) { Log("sprite_ids.txt missing -> fallback icons"); return; }
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0; s_spr[line] = atoi(eq + 1);
    }
    fclose(f);
}

static bool IsPlaceholder(int slot, int id) {
    const char* s = GGetStr(slot, 0, id);
    return s && strcmp(s, "UninitialisedStringID") == 0;
}
static void CopyRow(int slot, int src, int dst, int fields) {
    for (int f = 0; f < fields; f++) {
        const RValue* v = GGet(slot, f, src);
        if (v) CopyValue(GArr(slot, f, dst), v);
    }
}

struct AbilityDef {
    int id, base;
    const char *key, *name, *desc, *rank1, *rank2;
    int iconFrame, incFrame;
    int cd;          // cooldown in seconds (field 21), 0 = keep the template's
    bool custom;     // effect implemented by the DLL (mgspells.cpp): script = Incantation_Blank
};

void* ScriptByIndex(int i, const char** name);
static int ScriptIndex(const char* want) {
    for (int i = 0; i < 4000; i++) { const char* n = nullptr; if (ScriptByIndex(i, &n) && n && strcmp(n, want) == 0) return i; }
    return -1;
}
int ModSprite(const char* n) { return Spr(n, -1); }
static void DefineAbility(AbilityDef a) {
    if (a.id >= 303) a.iconFrame = a.incFrame = a.id >= 336 ? a.id - 302 : a.id - 303;   // 33 is Starlight Breaker: 336.. -> 34..
    if (a.id == AB_PROTECTION) a.iconFrame = a.incFrame = 33;   // Starlight Breaker: v3 sheet frame 33
    CopyRow(G_ABIL, a.base, a.id, 40);
    // a field the template leaves unset (its row ends before the template's id) must still reach our id:
    // the game reads e.g. field 17 of every race ability and stops on "index out of bounds" otherwise
    { const RValue* top = GlobalSlot(G_ABIL); int rows = top && (top->kind & 0xFFFFFF) == VALUE_ARRAY && top->arr ? top->arr->numRows : 0;
      for (int f = 0; f < rows && f < 40; f++) if (!GGet(G_ABIL, f, a.id)) GSetReal(G_ABIL, f, a.id, 0);
    }
    GSetStr(G_ABIL, 0, a.id, a.key);
    GSetStr(G_ABIL, 1, a.id, a.name);
    GSetStr(G_ABIL, 2, a.id, a.desc);
    GSetStr(G_ABIL, 3, a.id, a.rank1 ? a.rank1 : "");
    GSetStr(G_ABIL, 4, a.id, a.rank2 ? a.rank2 : "");
    if (GGetStr(G_ABIL, 5, a.id)) GSetStr(G_ABIL, 5, a.id, "");   // the template's rank-3 text (e.g. Spark) is not ours
    bool v2 = a.id >= 303 || a.id == AB_PROTECTION;   // v2/v3 sheets: frame = id - 303 (Starlight Breaker 33)
    int sheet = Spr(v2 ? "mg_abilities_spr" : "nanoha_abilities_spr", -1), inc = Spr(v2 ? "mg_incantation_spr" : "nanoha_incantation_spr", -1);
    if (sheet >= 0 && a.iconFrame >= 0) { GSetReal(G_ABIL, 10, a.id, sheet); GSetReal(G_ABIL, 11, a.id, a.iconFrame); }
    if (inc >= 0 && a.incFrame >= 0) { GSetReal(G_ABIL, 12, a.id, inc); GSetReal(G_ABIL, 13, a.id, a.incFrame); }
    bool passive = GGetReal(G_ABIL, 23, a.id, 0) > 0.5;   // field 23 = passive (template SwiftSteps keeps Passive_Blank, not bindable)
    if (a.custom && !passive) {   // DLL spell: the incantation runs the do-nothing Incantation_Blank (hooked in magic.cpp)
        static int blank = ScriptIndex("gml_Script_Incantation_Blank");
        if (blank >= 0) GSetReal(G_ABIL, 19, a.id, blank);
        else Log("Incantation_Blank not found -> %s keeps its base effect", a.key);
    }
    if (a.cd > 0) GSetReal(G_ABIL, 21, a.id, a.cd * 60);
}

static void Fmt(char* b, size_t n, const RValue* v) {
    if (!v) snprintf(b, n, "-");
    else if ((v->kind & 0xFFFFFF) == VALUE_REAL) snprintf(b, n, "%g", v->real);
    else if ((v->kind & 0xFFFFFF) == VALUE_STRING && v->str) snprintf(b, n, "'%.20s'", v->str->str);
    else snprintf(b, n, "k%d", v->kind & 0xFFFFFF);
}
static void DumpClassTable() {   // research aid: rank / prerequisite fields of every class
    for (int id = 0; id < 120; id++) {
        char line[2400]; int m = snprintf(line, sizeof line, "CLS %3d:", id);
        for (int f = 0; f < 60 && m < 2000; f++) {
            if (f == 3) continue;
            char b[64]; Fmt(b, sizeof b, GGet(G_CLASS, f, id));
            m += snprintf(line + m, sizeof line - m, " %d=%s", f, b);
        }
        Log("%s", line);
    }
    for (int id = 0; id < 321; id++) {
        char line[2400]; int m = snprintf(line, sizeof line, "ABL %3d:", id);
        bool full = id == 131 || id == 132 || id == 133 || id == 219 || id == 220 || id == 221 || id == 264 || id == 265 || id == 266 || id == 222 || id == 299 || id == 290 || id == 303 || id == 309 || id == 195;
        static const int fs8[] = {0, 1, 19, 20, 21, 22, 10, 11}; int fsall[40]; for (int i = 0; i < 40; i++) fsall[i] = i;
        const int* fs = full ? fsall : fs8; int nf = full ? 40 : 8;
        for (int fi = 0; fi < nf; fi++) { int f = fs[fi]; char b[64]; Fmt(b, sizeof b, GGet(G_ABIL, f, id)); m += snprintf(line + m, sizeof line - m, " %d=%s", f, b); }
        Log("%s", line);
    }
}

struct ClassDef {
    int id, tmpl, rank, prereq, branchIdx, startable;
    const char *key, *name, *code, *desc;
    int ab[3], maxr[3];
    const char* icon;
    int points;               // class points (field 22)
    int lvlField, lvlAmount;  // per-level stat (fields 40..47 = CON DEF STR ENG DEX SPD INT CHM), applied by LearnClass
};
static const AbilityDef kAbils[] = {
    // Magical Girl (base): transformation and the soul gem
    {303, 290, "MGTransform", "Transformation", "Become a magical girl for 20 s:#damage taken -20%, +2% energy per second.", "20 s.", "30 s, and removes your debuffs.", -1, -1, 40, true},
    {304, 23, "MGResonance", "Soul Gem Resonance", "Passive. While your energy is at 50% or more,#magical-girl spells hit 10% harder.#Kills restore 5% energy.", "Spells +10%, kills +5% energy.", "Spells +20%, kills +8% energy.", -1, -1, 0, true},
    {305, 23, "MGSoulBody", "Soul Gem Body", "Passive. The body is only a shell for the soul gem:#damage taken -10%, each hit taken restores 1% energy.", "Damage taken -10%, +1% energy per hit.", "Damage taken -15%, +2% energy per hit.", -1, -1, 0, true},
    // Nanoha
    {AB_SHOOTER, 131, "DivineShooter", "Divine Shooter", "Homing spheres, 30% INT damage each.#They are turrets for Divine Buster II.", "2 spheres.", "4 spheres.", 0, 0, 1, false},
    {AB_BUSTER, 182, "DivineBuster", "Divine Buster", "Multi-hit beam: 5 hits, 35% INT each.", nullptr, "Each sphere from the last 5 s fires#an extra beam: 35% damage, max 4.", 1, 1, 3, false},
    {AB_PROTECTION, 290, "StarlightBreaker", "Starlight Breaker", "Gather the magic around you for 2 s,#then fire a giant beam toward the cursor:#12 hits of 45% INT to everything in its path.", nullptr, nullptr, 33, 33, 30, true},
    // Madoka
    {306, 285, "MdkArrow", "Arrow of Light", "Arrows of light, 100% INT damage each.#Witch: +2 volleys (Half-Witch +1).", "2 arrows.", "4 arrows.", -1, -1, 1, false},
    {307, 270, "MdkHope", "Light of Hope", "Heal an ally for about 140% INT#and bless it for 8 s (3% health per second).", nullptr, "Blessing lasts 15 s.", -1, -1, 6, false},
    {308, 290, "MdkRain", "Rain of Flowers", "An arrow into the sky: 12 arrows rain down#around the target, 50% INT each.", nullptr, nullptr, -1, -1, 12, true},
    // Homura
    {309, 290, "HmrStop", "Time Stop", "Enemies within 10 tiles stop completely for 4 s.#Cooldown 25 s.", "4 s.", "6 s.", -1, -1, 25, true},
    {310, 290, "HmrArsenal", "Arsenal", "Weapons from the shield, aimed at the cursor:#a pistol, 3 shots of 60% INT.", "Pistol: 3 shots.", "Then an SMG: 14 shots of 22% INT.", -1, -1, 2, true},
    {311, 290, "HmrRewind", "Rewind", "Back to where you stood 2 s ago; health of 3 s ago#(never lower) +20% max health, debuffs dropped;#enemies at the spot you leave stop in time for 1.5 s.", nullptr, nullptr, -1, -1, 14, true},
    // Fate
    {312, 211, "FateLancer", "Photon Lancer", "Lightning bolts, 100% INT each,#25% chance to paralyse for 1 s.", "2 bolts.", "3 bolts.", -1, -1, 1, false},
    {313, 212, "FateSonic", "Sonic Move", "Dash at blinding speed, then Sonic for 3 s#(you act 35% faster).", nullptr, "A lightning strike at the end of the dash.", -1, -1, 4, false},
    {314, 290, "FateThunder", "Thunder Rage", "6 lightning strikes around the nearest enemy,#60% INT each, paralyse 1.5 s.", nullptr, nullptr, -1, -1, 15, true},
    // Witch
    {315, 293, "WitchForm", "Witchification", "Toggle: witch form.#Damage x1.5, 1 HP per hit.#Corruption x1.5, witch spells.#Full gauge: witch forever, half healing.", nullptr, "Damage x1.7, corruption x1.3.", -1, -1, 3, true},
    {316, 290, "WitchFamiliar", "Summon Familiar", "Summon a familiar of your branch (max 3).", "Familiar.", "Stronger familiar.", -1, -1, 10, true},
    {317, 290, "WitchCurse", "Grief Orb", "An orb of grief: 60% INT and Curse for 6 s#(30% INT per second, healing halved).", nullptr, "Curse 10 s.", -1, -1, 4, true},
    // Half-witch
    {318, 293, "HalfWitchForm", "Half-Witchification", "Toggle: half-witch form, needs 50%.#Damage x1.2, 1 HP every 3rd hit.#Ends below 25% corruption.", nullptr, "Damage x1.3, 1 HP every 5th hit, ends below 15%.", -1, -1, 3, true},
    {319, 290, "HWFamiliar", "Lesser Familiar", "Summon a familiar of your branch (max 1).", "Familiar.", "Stronger familiar.", -1, -1, 15, true},
    {320, 293, "HWFangs", "Corroding Fangs", "Toggle stance, each use: Strength, Dexterity, Speed, off.#+3 to that stat. Your hits may erode#(damage taken +25% for 3 s): 20%.", "+3, erosion 20%.", "+5, erosion 35%.", -1, -1, 1, true},
    // Ultimate Madoka
    {321, 290, "UMLaw", "Law of Cycles", "Full heal, corruption to zero, and 200% INT#holy damage to every enemy nearby.", nullptr, nullptr, -1, -1, 60, true},
    {322, 290, "UMArrow", "Arrow of Salvation", "An arrow to the heavens: a giant arrow of light falls on#the nearest enemy, a pillar of light: 8 hits of 50% INT,#then 6 arrows scatter to the enemies around (50% INT).", nullptr, "Pillar: 12 hits.", -1, -1, 10, true},
    {323, 290, "UMWings", "Angel Wings", "Wings for 15 s: you and nearby allies are blessed#(3% health per second), damage taken -20%,#no corruption.", nullptr, nullptr, -1, -1, 45, true},
    // Devil Homura
    {324, 290, "DHWings", "Devil Wings", "Black wings for 15 s: damage taken -30%,#your hits curse for 3 s.", nullptr, nullptr, -1, -1, 40, true},
    {325, 290, "DHDolls", "Clara Dolls", "Summon 2 Clara Dolls (familiars).", nullptr, nullptr, -1, -1, 30, true},
    {326, 290, "DHOrder", "Order of Love", "Rewrite the rules: enemies around the nearest enemy#are bound for 4 s and take 120% INT.", nullptr, nullptr, -1, -1, 30, true},
    // Kriemhild Gretchen (Witch of Salvation)
    {327, 290, "KGSalvation", "Salvation", "Drain every enemy nearby: 80% INT each,#healing you the same amount.", nullptr, nullptr, -1, -1, 20, true},
    {328, 290, "KGChorus", "Chorus", "Summon 3 choir familiars at once.", nullptr, nullptr, -1, -1, 40, true},
    {329, 290, "KGTower", "Tower of Grief", "Two black towers rise around the nearest enemy for 4 s;#the weeping witch between them deals 50% INT#every 0.5 s around her and slows.", nullptr, "6 s.", -1, -1, 15, true},
    // Homulilly (Witch of the Nutcracker)
    {330, 290, "HLLegion", "Doll Legion", "Summon 3 Clara Dolls at once.", nullptr, nullptr, -1, -1, 40, true},
    {331, 290, "HLRail", "Guillotine Rail", "Rails of iron slam through the nearest enemy#from random angles: 5 rails, 35% INT to everyone#on each, time stops 1 s on hit.", nullptr, "7 rails.", -1, -1, 8, true},
    {332, 23, "HLFilm", "Film of Memories", "Passive. Your spells are kept on film:#every 3rd damaging spell is replayed#1 s later at 60% power.", "Every 3rd, 60%.", "Every 2nd, 80%.", -1, -1, 0, true},
    // Exceed Mode (Nanoha)
    {336, 290, "ExExcellion", "Excellion Buster", "A.C.S.: four spheres pin the nearest enemy and fire into it#(4 x 4 hits of 20% INT) while a buster strikes from you#(6 hits of 40% INT), then everything explodes (150% INT).", nullptr, "Damage +20%.", -1, -1, 12, true},
    {337, 23, "ExJacket", "Exceed Jacket", "Passive. The full-combat barrier jacket:#spell damage +25%, damage taken -15%,#but spells cost 30% more energy.", "Damage +25%, taken -15%.", "Damage +30%, taken -20%.", -1, -1, 0, true},
    {338, 293, "ExBlaster", "Blaster System", "Toggle: limit break. Spell damage +40%,#Excellion Buster +25%, but every spell#costs 4% of your maximum health.", nullptr, nullptr, -1, -1, 1, true},
    // Sonic Form (Fate)
    {339, 290, "SoRiotZamber", "Riot Zamber", "Blink to the nearest enemy and cut it with#twin blades of lightning: 6 slashes of 45% INT#(15% around it), the last paralyses 1 s.", nullptr, "Slashes +20%.", -1, -1, 6, true},
    {340, 23, "SoJacket", "Sonic Jacket", "Passive. Armour cut to almost nothing:#SPD +2, you act 15% faster, weapon damage +30%,#but you take 35% more damage.", "Weapon damage +30%.", "Weapon damage +40%.", -1, -1, 0, true},
    {341, 293, "SoDrive", "Sonic Drive", "Toggle: act 35% faster; your weapon hits call#down lightning (25% INT).#Drains 1% energy per second.", nullptr, nullptr, -1, -1, 1, true},
    // Witch race passives (shown on the race; effects in main.cpp Damage hook / familiars)
    {333, 23, "WitchLabyrinth", "Labyrinth", "Enemies near you take 10% more damage.", nullptr, nullptr, -1, -1, 0, true},
    {334, 23, "WitchBody", "Body of Grief", "You take 10% less damage.", nullptr, nullptr, -1, -1, 0, true},
    {335, 23, "WitchLord", "Lord of Familiars", "+1 familiar, familiars deal 25% more damage.", nullptr, nullptr, -1, -1, 0, true},
    // Girl race (girl.cpp)
    {342, 293, "GirlDressUp", "Dress Up", "Change your look: the girl you are, or the barrier#jacket of any magical girl whose class you have learned.#Armour is not drawn over a girl.", nullptr, nullptr, -1, -1, 1, true},
    // ---- six-slot kits (design v2): each class gets a hidden companion class with a toggle, a passive and an active
    // (Witch / Half-Witch: three passives, the first a toggle). Effects: companion.cpp
    {344, 293, "NnhAxelFin", "Axel Fin", "Toggle: wings of light at your ankles.#Move 25% faster, immune to slows.#Drains 1% energy per second.", "Speed +25%.", "Speed +40%.", -1, -1, 1, true},
    {345, 23, "NnhGather", "Magic Gathering", "Passive. 20% of the energy you spend lingers as residual magic#(up to 50). Starlight Breaker absorbs it all:#+1% damage per point, charges up to 1 s faster.", "20%, up to 50.", "30%, up to 80.", -1, -1, 0, true},
    {346, 290, "NnhBind", "Restrict Lock", "Rings of light bind the enemies within 2 tiles of the nearest#enemy in sight for 3 s; Divine Buster deals them +25%.#Needs line of sight.", "3 s, 2 tiles.", "4 s, 3 tiles.", -1, -1, 12, true},
    {347, 293, "MdkPierce", "Rose Bow: Pierce", "Toggle: Arrows of Light pass through enemies (not walls),#damage +20%, energy cost +50%.", "Damage +20%.", "Damage +35%.", -1, -1, 1, true},
    {348, 23, "MdkPrayer", "Gentle Prayer", "Passive. Healing you give +25%. The first time your health#drops below 30%, Light of Hope is ready again#(at most every 30 s).", "+25%, every 30 s.", "+40%, every 20 s.", -1, -1, 0, true},
    {349, 290, "MdkBarrier", "Guardian Barrier", "A pink dome around you for 6 s: allies inside take 35% less#damage, enemy missiles entering it are erased.", "6 s.", "9 s.", -1, -1, 30, true},
    {350, 293, "HmrSlow", "Shield of Time: Slow Flow", "Toggle: enemies within 5 tiles act 25% slower.#Drains 1.5% energy per second.", "Slow 25%.", "Slow 40%.", -1, -1, 1, true},
    {351, 23, "HmrLoops", "Countless Loops", "Passive. A hit may be turned back in time (no damage).#Once per floor a fatal blow is always turned back:#at least 40% health, a moment invincible. Rewind cooldown shorter.", "15%; Rewind cooldown -30%; 1 s invincible.", "25%; Rewind cooldown -50%; 2 s invincible.", -1, -1, 0, true},
    {352, 290, "HmrBomb", "Homemade Bomb", "A pipe bomb from the shield, thrown toward the cursor:#it bounces off walls and explodes after 1 s#(150% INT within 2 tiles, only what the blast can see).", "1 bomb.", "3 bombs.", -1, -1, 6, true},
    {353, 293, "FateHaken", "Haken Form", "Toggle: the scythe. Weapon hits add 30% INT lightning#and restore 1% energy; spell damage -15%.", "Lightning 30% INT.", "Lightning 45% INT.", -1, -1, 1, true},
    {354, 23, "FateElectric", "Electric Affinity", "Passive. Lightning spells +15%; paralysed enemies#take 20% more damage from you.", "+15% / +20%.", "+25% / +30%.", -1, -1, 0, true},
    {355, 290, "FatePhalanx", "Phalanx Shift", "A phalanx of photon lances behind you: 30 lances in 3 s#at the enemies near the cursor, 25% INT each, may paralyse.#Lances shatter on walls.", "30 lances.", "38 lances, then a giant lance (200% INT).", -1, -1, 25, true},
    {356, 293, "WitchKiss", "Witch's Kiss", "Toggle: enemies in sight within 4 tiles carry the kiss:#20% slower, 10% INT curse damage per second.#Drains 2% energy per second, corruption x1.25.", "10% INT, 4 tiles.", "15% INT, 5 tiles.", -1, -1, 1, true},
    {357, 23, "WitchFeast", "Feeding on Despair", "Passive. A witch feeds on despair: an enemy that dies#under your curse (Grief Orb, Witch's Kiss)#restores 3% health and 5% energy.", "3% health, 5% energy.", "5% health, 8% energy.", -1, -1, 0, true},
    {358, 23, "WitchNest", "Nest of Familiars", "Passive. Familiars have 30% more health;#when one dies you recover 5% health.", "+30%, 5%.", "+50%, 8%.", -1, -1, 0, true},
    {359, 293, "HWSuppress", "Suppressed Despair", "Toggle: corruption grows 40% slower,#spell damage -15%.", "-40% / -15%.", "-50% / -10%.", -1, -1, 1, true},
    {360, 23, "HWEdge", "Power of the Brink", "Passive. Above 50% corruption each point adds 0.3% damage#(up to +15%).", "Up to +15%.", "0.4% a point, up to +20%.", -1, -1, 0, true},
    {361, 23, "HWReason", "Lingering Reason", "Passive. At 90% corruption 20% of it is purified at once#(every 60 s).", "20%, every 60 s.", "30%, every 45 s.", -1, -1, 0, true},
    {362, 293, "UMAdvent", "Advent of the Goddess", "Toggle: within 6 tiles allies regain 1% health a second,#enemies deal 15% less damage. Drains 1.5% energy per second.", "1% / -15%.", "1.5% / -25%.", -1, -1, 1, true},
    {363, 23, "UMConcept", "Omnipresent Concept", "Passive. Corruption grows 50% slower,#kills purify twice as much.", "Corruption -50%.", "Corruption -70%.", -1, -1, 0, true},
    {364, 290, "UMSpaceArrow", "Arrow Through Time", "A giant arrow toward the cursor that crosses the whole#screen and everything in it (through walls): 300% INT,#purifies 20% of your corruption.", "300% INT, 20%.", "400% INT, 35%.", -1, -1, 40, true},
    {365, 293, "DHDomain", "Domain of the Devil", "Toggle: enemies in sight within 6 tiles cannot heal#and move 20% slower. Drains 1% energy per second.", "6 tiles, 20%.", "8 tiles, 30%.", -1, -1, 1, true},
    {366, 23, "DHLove", "Love Beyond Good and Evil", "Passive. Corruption no longer clouds you;#every 2% of it adds 1% damage (up to +40%).", "Up to +40%.", "Up to +50%.", -1, -1, 0, true},
    {367, 290, "DHFeathers", "Dance of Black Feathers", "Black wings fan 16 feathers toward the cursor:#40% INT each, curse 3 s. Feathers stick in walls.", "16 feathers.", "24 feathers.", -1, -1, 10, true},
    {368, 293, "KGHeaven", "Heaven of Salvation", "Toggle: enemies within 8 tiles are slowly pulled to you#(25% slower), you take 15% less damage.#Drains 2% energy per second.", "Damage taken -15%.", "Damage taken -25%.", -1, -1, 1, true},
    {369, 23, "KGDevour", "Grief That Devours the World", "Passive. Each kill on this floor adds 1 maximum health#(up to +30).", "+1, up to +30.", "+2, up to +50.", -1, -1, 0, true},
    {370, 290, "KGAscend", "Ascension", "Enemies within 3 tiles of the cursor are lifted into the sky#for 2 s, then fall: 150% INT (through walls).", "2 s, 150% INT.", "3 s, 200% INT.", -1, -1, 20, true},
    {371, 293, "HLMarch", "March of the Nutcracker", "Toggle: Clara Dolls attack 30% faster and follow you.#Drains 1% energy per second.", "Attack speed +30%.", "Attack speed +50%.", -1, -1, 1, true},
    {372, 23, "HLPrison", "Prison of Memories", "Passive. Every time stop lasts 25% longer; enemies hit by#Guillotine Rail stay stopped 0.5 s more.", "+25%, +0.5 s.", "+40%, +1 s.", -1, -1, 0, true},
    {373, 290, "HLGuillotine", "Guillotine", "A guillotine falls on the nearest enemy in sight: 250% INT.#Non-boss enemies below 15% health are executed.", "Execute below 15%.", "Execute below 25%.", -1, -1, 18, true},
    {374, 293, "ExAccel", "Accel Shooter Field", "Toggle: 4 spheres circle you and fire at an enemy in sight#every second (20% INT each). Drains 1.5% energy per second.", "4 spheres.", "6 spheres.", -1, -1, 1, true},
    {375, 23, "ExBits", "Strike Bits", "Passive. While Blaster System is on, 2 bits fire your#Divine Buster and Excellion Buster with you (30% damage).", "2 bits.", "4 bits.", -1, -1, 0, true},
    {376, 290, "ExWideGuard", "Wide Area Protection", "A huge shield for 8 s absorbs 5 hits (40% INT each);#it knocks back the enemies around as it opens.", "5 hits.", "8 hits.", -1, -1, 30, true},
    {377, 293, "SoFlash", "Flash Strike", "Toggle: move 40% faster; the first attack after moving#3 tiles deals +50%. Drains 1% energy per second.", "First strike +50%.", "First strike +80%.", -1, -1, 1, true},
    {378, 23, "SoAfterimage", "Afterimage", "Passive. With Sonic, 20% chance to dodge a hit completely,#leaving an afterimage that taunts enemies for 1 s.", "20%.", "30%.", -1, -1, 0, true},
    {379, 290, "SoZamberBreaker", "Plasma Zamber Breaker", "A giant blade of lightning falls toward the cursor:#8 hits, 400% INT in all, paralyse 2 s (through walls).", "400% INT.", "520% INT.", -1, -1, 35, true},
    {343, 293, "GirlGearShow", "Show Equipment", "Toggle: draw your worn armour over your outfit#(off: only the outfit is shown).", nullptr, nullptr, -1, -1, 1, true},
    // Sayaka Miki (melee swordfighter & regeneration)
    {380, 290, "SykPresto", "Presto Slash", "Step forward and unleash 3 rapid aqua cutlass slashes#(55% INT each) in a front arc; each slash heals 1% max HP.#Blocked by walls.", "3 slashes.", "4 slashes.", -1, -1, 3, true},
    {381, 290, "SykRondo", "Sword Rondo", "Project 4 cutlasses orbiting you for 8 s: they slice adjacent#enemies (35% INT/s), and each melee swing fires 1 blade#toward your aim (65% INT).", "4 cutlasses.", "6 cutlasses.", -1, -1, 10, true},
    {382, 290, "SykPain", "Pain Suppression", "Shut off pain for 8 s: damage +25%, DEF +3, SPD +3,#regenerate 4% max HP/s, immune to slow and bind.#Costs +6% corruption on cast.", nullptr, nullptr, -1, -1, 28, true},
    // Oktavia von Seckendorff (Witch of the Mermaid)
    {383, 290, "OktWheel", "Wheel of Fate", "Roll a giant dark-gold wheel straight through walls,#crushing and knocking back enemies: 6 hits of 30% INT#(180% INT total).", "1 wheel (180% INT).", "2 intersecting wheels (150% INT each).", -1, -1, 7, true},
    {384, 290, "OktOrchestra", "Orchestra", "Summon 3 Orchestra familiars at once and gain#Sonic haste for 6 s.", "3 familiars, 6 s.", "Stronger familiars, 9 s.", -1, -1, 35, true},
    {385, 290, "OktCleave", "Lovestruck Cleave", "A phantom mermaid-knight greatsword cleaves a wide arc:#260% INT and Curse for 5 s; +35% damage vs cursed/slowed/bound#enemies, healing 15% of damage dealt.", nullptr, nullptr, -1, -1, 14, true},
    // Envoy Sayaka (Law of Cycles Envoy)
    {386, 290, "EnvCross", "Tidal Cross", "Twin sacred cutlasses carve an X-wave ahead:#2 slashes of 85% INT, purifying 2% corruption on hit.", "2 x 85% INT.", "2 x 115% INT + tidal burst.", -1, -1, 5, true},
    {387, 290, "EnvResonance", "Mermaid Concerto", "Your mastered mermaid knight resonates around you for 160% INT#and summons 2 Orchestra familiars.", "160% INT, 2 familiars.", "220% INT, blesses allies for 8 s.", -1, -1, 22, true},
    {388, 290, "EnvTide", "Oceanic Redemption", "A sacred ocean vortex (5 tiles): heal 35% max HP,#purify 25% corruption, cleanse debuffs, and deal 220% INT.", nullptr, nullptr, -1, -1, 35, true},
    // Sayaka companion kit (row 2)
    {389, 293, "SykTempo", "Aqua Tempo", "Toggle: channel magic into your body: STR/DEF/SPD/CON#each +(15% ENG + 10% INT), melee reach +6.#Drains 1% energy per second.", "15% ENG + 10% INT, reach +6.", "25% ENG + 15% INT, reach +10.", -1, -1, 1, true},
    {390, 23, "SykShell", "Hollow Shell", "Passive. Per 5% missing HP, melee and spell damage +1.5%#(up to +30%). Direct melee hits restore 1.5% energy#and purify 0.4% corruption.", "+1.5% / 5% (max +30%), +1.5% energy.", "+2.5% / 5% (max +50%), +2.5% energy.", -1, -1, 0, true},
    {391, 290, "SykTempest", "Cutlass Tempest", "Rain 8 cutlasses into a forward fan (45% INT each),#leaving a 3 s blade field that slows enemies by 30%.", "8 cutlasses, 3 s.", "12 cutlasses, 4 s.", -1, -1, 14, true},
    // Oktavia companion kit (row 2)
    {392, 293, "OktHall", "Concert Hall", "Toggle: 5-tile crimson stave hall: enemies in sight slowed 25%,#your damage +15% and damage taken -15%.#Drains 1.5% energy per second.", "5 tiles, +15% / -15%.", "6 tiles, +25% / -25%.", -1, -1, 1, true},
    {393, 23, "OktArmor", "Rusted Knight Armor", "Passive. Direct damage taken -15%; close attackers take 40% INT#water-and-gear thorns. Each active familiar grants +5% damage#(up to 3).", "-15%, 40% INT, +5% per familiar.", "-25%, 65% INT, +8% per familiar.", -1, -1, 0, true},
    {394, 290, "OktFinale", "Finale: Rhapsody Maelstrom", "Ultimate (through walls): maelstrom, wheels and knight blades#crash at the cursor: 16 hits of 24% INT (384% INT total),#binding enemies for 2.5 s.", "16 x 24% INT, bind 2.5 s.", "16 x 32% INT, bind 3.5 s.", -1, -1, 38, true},
    // Envoy Sayaka companion kit (row 2)
    {395, 293, "EnvAria", "Cycle Aria", "Toggle: allies within 5 tiles heal 1% HP/s, and each melee#swing launches a 30% INT water wave.#Drains 1.5% energy per second.", "1% HP/s, 30% INT wave.", "1.5% HP/s, 45% INT wave.", -1, -1, 1, true},
    {396, 23, "EnvClear", "Clear Heartbeat", "Passive. Corruption gain -40%, kill purification x1.5.#Below 30% corruption, damage +15%.", "-40%, purify x1.5, +15%.", "-60%, purify x2.0, +25%.", -1, -1, 0, true},
    {397, 290, "EnvSymphony", "Sword Saint Symphony", "Ultimate (through walls): sacred knight blade and 12 heavenly#cutlasses slash around the cursor: 12 hits of 34% INT,#purifies 15% corruption.", "12 x 34% INT, purify 15%.", "12 x 44% INT, purify 25%.", -1, -1, 36, true},
};
static const ClassDef kClasses[] = {
    {C_MAGICALGIRL, 102, 0, 0, 0, 1, "MagicalGirl", "Magical Girl", "MGrl1",
        "Made a contract and received a soul gem. ENG +3 at the start.#Magical-girl spell damage x(1 + 4% ENG + 1% INT).#Spending energy builds corruption, kills purify it (HUD gauge).", {303, 304, 305}, {2, 2, 2}, "mg_icon_magicalgirl", 5, 43, 3},
    {C_NANOHA, 77, 1, C_MAGICALGIRL, 0, 0, "Nanoha", "Nanoha", "Nnha1",
        "The White Devil of Mid-Childa. Talks with very large beams.", {AB_SHOOTER, AB_BUSTER, AB_PROTECTION}, {2, 2, 1}, "nanoha_icon_spr", 5, 0, 0},
    {C_MADOKA, 77, 1, C_MAGICALGIRL, 0, 0, "Madoka", "Madoka", "Mdka1",
        "A kind girl whose wish could rewrite the rules of the world.", {306, 307, 308}, {2, 2, 1}, "mg_icon_madoka", 5, 0, 0},
    {C_HOMURA, 77, 1, C_MAGICALGIRL, 0, 0, "Homura", "Homura", "Hmra1",
        "She has walked the same month over and over again,#with a shield full of borrowed weapons.", {309, 310, 311}, {2, 2, 1}, "mg_icon_homura", 5, 0, 0},
    {C_FATE, 77, 1, C_MAGICALGIRL, 0, 0, "Fate", "Fate", "Fate1",
        "A lightning-fast mage with a golden scythe.", {312, 313, 314}, {2, 2, 1}, "mg_icon_fate", 5, 0, 0},
    {C_WITCH, 65, 2, C_NANOHA, 0, 0, "Witch", "Witch", "Witch",
        "The soul gem turned black. Witch form: damage x1.5, 1 HP per hit.#A full corruption gauge makes the change permanent.#Needs any magical-girl branch. Excludes Half-Witch,#Ultimate Madoka and Devil Homura.", {315, 316, 317}, {2, 2, 1}, "mg_icon_witch", 5, 0, 0},
    {C_HALFWITCH, 65, 2, C_NANOHA, 1, 0, "HalfWitch", "Half-Witch", "HWtch",
        "Holds the grief at bay, but only just. Half-Witch form at 50% corruption:#damage x1.2, 1 HP every 3rd hit.#Needs any magical-girl branch. Excludes Witch,#Ultimate Madoka and Devil Homura.", {318, 319, 320}, {2, 2, 1}, "mg_icon_halfwitch", 5, 0, 0},
    {C_ULTMADOKA, 65, 2, C_MADOKA, 0, 0, "UltMadoka", "Ultimate Madoka", "UMdka",
        "The concept that saves every magical girl from despair.#Needs Madoka. Excludes Witch and Half-Witch.", {321, 322, 323}, {1, 2, 2}, "mg_icon_ultmadoka", 5, 0, 0},
    {C_DEVILHOMURA, 65, 2, C_HOMURA, 0, 0, "DevilHomura", "Devil Homura", "DHmra",
        "Love that tore the law of cycles apart.#Needs Homura. Excludes Witch and Half-Witch.", {324, 325, 326}, {2, 2, 1}, "mg_icon_devilhomura", 5, 0, 0},
    {C_KRIEMHILD, 65, 2, C_MADOKA, 1, 0, "Kriemhild", "Witch of Salvation", "Krmhd",
        "Kriemhild Gretchen: she would save the whole world, by taking it.#Needs Madoka and Witch.", {327, 328, 329}, {2, 1, 2}, "mg_icon_kriemhild", 5, 0, 0},
    {C_HOMULILLY, 65, 2, C_HOMURA, 1, 0, "Homulilly", "Witch of the Nutcracker", "Hmlly",
        "Homulilly: a witch of memories, served by her Clara Dolls.#Needs Homura and Witch.", {330, 331, 332}, {1, 2, 2}, "mg_icon_homulilly", 5, 0, 0},
    {C_EXCEED, 65, 2, C_NANOHA, 0, 0, "ExceedMode", "Exceed Mode", "Excd1",
        "A barrier jacket made only for battle: speed and economy#traded for absolute power. Needs Nanoha.#Strengthens Nanoha: Shooter +1 volley, Buster x2 hits,#Starlight Breaker wider with 16 hits.", {336, 337, 338}, {2, 2, 1}, "nanoha_icon_spr", 5, 0, 0},
    {C_SONIC, 65, 2, C_FATE, 0, 0, "SonicForm", "Sonic Form", "Sonc1",
        "Armour cut thinner for blinding speed: a double-edged#form for close combat. Needs Fate.#Strengthens Fate: Photon Lancer +1 bolt,#Sonic Move cooldown halved, Thunder Rage +3 strikes.", {339, 340, 341}, {2, 2, 1}, "mg_icon_fate", 5, 0, 0},
    {C_SAYAKA, 77, 1, C_MAGICALGIRL, 0, 0, "Sayaka", "Sayaka", "Syka1",
        "A heroic cutlass swordfighter whose wish for healing#gave her peerless regeneration and relentless close combat.", {380, 381, 382}, {2, 2, 1}, "mg_icon_sayaka", 5, 0, 0},
    {C_ENVOYSAYAKA, 65, 2, C_SAYAKA, 0, 0, "EnvoySayaka", "Envoy of the Cycles", "EnvSy",
        "Returned from the Law of Cycles with her mermaid knight#fully mastered. Needs Sayaka. Excludes Witch and Half-Witch.", {386, 387, 388}, {2, 2, 1}, "mg_icon_envoysayaka", 5, 0, 0},
    {C_OKTAVIA, 65, 2, C_SAYAKA, 1, 0, "Oktavia", "Witch of the Mermaid", "Oktva",
        "Oktavia von Seckendorff: an armoured mermaid knight in a#concert hall of wheels and grief. Needs Sayaka and Witch.", {383, 384, 385}, {2, 2, 1}, "mg_icon_oktavia", 5, 0, 0},
};

static bool DefineClass(const ClassDef& c, bool force = false) {
    if (!force && !IsPlaceholder(G_CLASS, c.id)) { Log("class id %d not free -> %s disabled", c.id, c.key); return false; }
    for (int a : c.ab)
        if (!force && !IsPlaceholder(G_ABIL, a)) { Log("ability id %d not free -> %s disabled", a, c.key); return false; }
    for (const AbilityDef& a : kAbils)
        for (int x : c.ab) if (a.id == x) { DefineAbility(a); s_modAbil[a.id] = 1; }
    CopyRow(G_CLASS, c.tmpl, c.id, 60);
    GSetStr(G_CLASS, 0, c.id, c.key);
    GSetStr(G_CLASS, 1, c.id, c.name);
    GSetStr(G_CLASS, 2, c.id, c.code);
    GSetStr(G_CLASS, 3, c.id, c.desc);
    GSetReal(G_CLASS, 4, c.id, c.startable);
    GSetReal(G_CLASS, 6, c.id, c.id);   // own class line: never replaces the class it builds on (field 6 = line)
    GSetReal(G_CLASS, 7, c.id, c.id);
    for (int i = 0; i < 3; i++) {
        GSetReal(G_CLASS, 8 + i, c.id, c.ab[i]);
        GSetReal(G_CLASS, 11 + i, c.id, c.maxr[i]);
        GSetReal(G_CLASS, 14 + i, c.id, c.ab[i] == 304 || c.ab[i] == 305 || c.ab[i] == 332 || c.ab[i] == 337 || c.ab[i] == 340 ? 1 : 0);    // passive flags
    }
    GSetReal(G_CLASS, 17, c.id, c.rank);
    GSetReal(G_CLASS, 18, c.id, c.prereq);
    GSetReal(G_CLASS, 19, c.id, 0);
    GSetReal(G_CLASS, 28, c.id, c.branchIdx);
    // per-level stats (LearnClass adds fields 40..47 to LvlCON LvlDEF LvlSTR LvlENG LvlDEX LvlSPD LvlINT LvlCHM, 48 to AttributePointsPerLevel)
    for (int i = 0; i < 8; i++) GSetReal(G_CLASS, 40 + i, c.id, 0);   // 48 (attribute points per level) stays the template's
    if (c.lvlField >= 40 && c.lvlField <= 47) {
        // Magical Girl: no per-level growth (its +3 ENG is a one-time start bonus, see magic.cpp FixStartGrowth)
        GSetReal(G_CLASS, c.lvlField, c.id, c.id == C_MAGICALGIRL ? 0 : c.lvlAmount);
    }
    GSetReal(G_CLASS, 22, c.id, c.points);   // class points
    if (c.id == C_MAGICALGIRL) {
        // 32..39 (CON DEF ENG STR DEX SPD INT CHM) are race base stats; start classes keep 3 (unused).
        for (int i = 0; i < 8; i++) GSetReal(G_CLASS, 32 + i, c.id, 3);
        // The start bonus itself is applied after SetUp_Caster (main.cpp) and shown on the creation screen.
        static bool once; if (!once) { once = true; extern void StartStatsInit(int, int); StartStatsInit(c.id, MgStartEng()); }
    }
    int icon = Spr(c.icon, -1);
    if (icon >= 0) GSetReal(G_CLASS, 27, c.id, icon);
    s_active[c.id] = true;
    Log("class %d %s injected (rank %d, prereq %d)", c.id, c.key, c.rank, c.prereq);
    return true;
}

// The Witch race's passives (333-335) belong to no class: define them on their own (magic.cpp puts them on the race row)
static void DefineRacePassives(bool force) {
    for (const AbilityDef& a : kAbils) if (a.id >= 333 && a.id <= 335) {
        if (!force && !IsPlaceholder(G_ABIL, a.id)) { Log("ability id %d not free -> witch race passive missing", a.id); continue; }
        DefineAbility(a); s_modAbil[a.id] = 1;
        GSetReal(G_ABIL, 17, a.id, 3);   // innate like the vanilla race passives (e.g. IncreasedLearn): no rank needed
    }
}
// The Girl race (id 45, a free race id): a human-like race offered at character creation, with its own body sprites
// (src/art/girls.py) and the Dress Up ability (girl.cpp). Field 24 = body sprite, 5 = set-up script (kept: SetUp_Human), 8..10 abilities.
enum { RACE_GIRL = 45, AB_DRESS = 342, AB_GEAR = 343 };
static bool s_girlRace;
void GirlRaceTexts() {
    if (!s_girlRace) return;
    extern void GirlUnlock(); GirlUnlock();
    extern const char* ModText(const char* key, const char* fallback);
    GSetStr(G_CLASS, 1, RACE_GIRL, ModText("race_girl", "Girl"));
    GSetStr(G_CLASS, 3, RACE_GIRL, ModText("race_girl_desc", "An ordinary girl, for now.#Dress Up shows the barrier jacket of any#magical girl class you learn."));
    GSetStr(G_CLASS, 25, RACE_GIRL, ModText("race_girl_essay", "Background#Somewhere a white cat is watching her,#waiting to ask about a contract."));
    GSetStr(G_CLASS, 26, RACE_GIRL, ModText("race_girl_life", ""));
    GSetStr(G_ABIL, 1, AB_DRESS, ModText("ab_dress_name", "Dress Up"));
}
static void DefineGirlRace(bool force) {
    if (!force && (!IsPlaceholder(G_CLASS, RACE_GIRL) || !IsPlaceholder(G_ABIL, AB_DRESS) || !IsPlaceholder(G_ABIL, AB_GEAR))) { Log("girl race id %d / ability %d not free -> no girl race", RACE_GIRL, AB_DRESS); return; }
    int body = Spr("girl_spr", -1);
    if (body < 0) { Log("girl_spr missing -> no girl race"); return; }
    for (const AbilityDef& a : kAbils) if (a.id == AB_DRESS || a.id == AB_GEAR) { DefineAbility(a); s_modAbil[a.id] = 1; GSetReal(G_ABIL, 17, a.id, 3); }
    CopyRow(G_CLASS, 1, RACE_GIRL, 60);   // the human row: stats, growth, flags
    GSetStr(G_CLASS, 0, RACE_GIRL, "GirlRace");
    GSetStr(G_CLASS, 2, RACE_GIRL, "Girl");
    GSetReal(G_CLASS, 4, RACE_GIRL, 1);   // offered at character creation
    // field 5 is the race's set-up script (SetUp_Human for the human row): kept, it fills the body variables
    GSetReal(G_CLASS, 6, RACE_GIRL, RACE_GIRL); GSetReal(G_CLASS, 7, RACE_GIRL, RACE_GIRL);
    const int ab[3] = {AB_DRESS, AB_GEAR, 16};   // Dress Up, Show Equipment, Sprint
    for (int i = 0; i < 3; i++) { GSetReal(G_CLASS, 8 + i, RACE_GIRL, ab[i]); GSetReal(G_CLASS, 11 + i, RACE_GIRL, 1); GSetReal(G_CLASS, 14 + i, RACE_GIRL, 1); }
    GSetReal(G_CLASS, 24, RACE_GIRL, body);
    s_girlRace = true;
    GirlRaceTexts();
    extern void GirlUnlock(); GirlUnlock();
    Log("race %d GirlRace injected (body sprite %d)", RACE_GIRL, body);
}

// ---- companion classes: the second row of three abilities. A hidden class on the same class line as its main
// class (the HUD merges the two into one six-icon column, each with its own ranks), learned together with it.
void* PlayerInst(); RValue* InstVar(void* inst, int slot);
static bool OwnsClassP(void* p, int cls) {
    RValue* v = p ? InstVar(p, 485) : nullptr;
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) return false;
    for (int r = 0; r < v->arr->numRows; r++) {
        ArrayRow* row = &v->arr->rows[r];
        if (row->length > 0 && (row->arr[0].kind & 0xFFFFFF) == VALUE_REAL && (int)row->arr[0].real == cls) return true;
    }
    return false;
}
struct CompanionDef { int main, id, ab[3]; };
static const CompanionDef kComp[] = {
    {C_NANOHA, 120, {344, 345, 346}}, {C_MADOKA, 121, {347, 348, 349}}, {C_HOMURA, 122, {350, 351, 352}}, {C_FATE, 123, {353, 354, 355}},
    {C_WITCH, 124, {356, 357, 358}}, {C_HALFWITCH, 125, {359, 360, 361}}, {C_ULTMADOKA, 126, {362, 363, 364}}, {C_DEVILHOMURA, 127, {365, 366, 367}},
    {C_KRIEMHILD, 128, {368, 369, 370}}, {C_HOMULILLY, 129, {371, 372, 373}}, {C_EXCEED, 130, {374, 375, 376}}, {C_SONIC, 131, {377, 378, 379}},
    {C_SAYAKA, 135, {389, 390, 391}}, {C_OKTAVIA, 136, {392, 393, 394}}, {C_ENVOYSAYAKA, 137, {395, 396, 397}},
};
int CompanionOf(int mainCls) { for (auto& c : kComp) if (c.main == mainCls && s_active[c.id]) return c.id; return -1; }
int CompanionMain(int cls) { for (auto& c : kComp) if (c.id == cls && s_active[c.id]) return c.main; return -1; }
bool IsCompanionClass(int cls) { return CompanionMain(cls) >= 0; }
static bool DefineCompanion(const CompanionDef& c, bool force) {
    if (!s_active[c.main]) return false;
    if (!force && !IsPlaceholder(G_CLASS, c.id)) { Log("companion id %d not free -> class %d keeps three slots", c.id, c.main); return false; }
    for (int a : c.ab) if (!force && !IsPlaceholder(G_ABIL, a)) { Log("ability id %d not free -> class %d keeps three slots", a, c.main); return false; }
    for (const AbilityDef& a : kAbils) for (int x : c.ab) if (a.id == x) { DefineAbility(a); s_modAbil[a.id] = 1; }
    CopyRow(G_CLASS, c.main, c.id, 64);
    for (int f = 40; f < 64; f++) if (!GGet(G_CLASS, f, c.id)) GSetReal(G_CLASS, f, c.id, 0);
    char key[48]; snprintf(key, sizeof key, "%sKit", GGetStr(G_CLASS, 0, c.main) ? GGetStr(G_CLASS, 0, c.main) : "Mg");
    GSetStr(G_CLASS, 0, c.id, key);
    GSetReal(G_CLASS, 4, c.id, 0);        // never offered at character creation
    GSetReal(G_CLASS, 6, c.id, c.main);   // the main class's line: one HUD column
    GSetReal(G_CLASS, 7, c.id, c.main);
    GSetReal(G_CLASS, 18, c.id, -1);      // no parent: never drawn in the class tree
    GSetReal(G_CLASS, 19, c.id, 0);
    GSetReal(G_CLASS, 22, c.id, 6);       // 3 abilities x 2 ranks
    for (int i = 0; i < 3; i++) {
        GSetReal(G_CLASS, 8 + i, c.id, c.ab[i]);
        GSetReal(G_CLASS, 11 + i, c.id, 2);
        GSetReal(G_CLASS, 14 + i, c.id, GGetReal(G_ABIL, 23, c.ab[i], 0) > 0.5 ? 1 : 0);   // passive flags
    }
    for (int i = 0; i < 8; i++) GSetReal(G_CLASS, 40 + i, c.id, 0);   // no growth of its own
    GSetReal(G_CLASS, 48, c.id, 0);
    s_active[c.id] = true;
    return true;
}
static void DefineCompanions(bool force) {
    int n = 0; for (auto& c : kComp) if (DefineCompanion(c, force)) n++;
    Log("companion classes: %d of %d (six ability slots)", n, (int)(sizeof kComp / sizeof *kComp));
}
// every main class the player owns brings its companion (new learning, old saves)
void CompanionEnsure(void* p) {
    static GmlScript learn = (GmlScript)FindScript("gml_Script_LearnClass");
    if (!p || !learn) return;
    for (auto& c : kComp) {
        if (!s_active[c.id] || !OwnsClassP(p, c.main) || OwnsClassP(p, c.id)) continue;
        RValue a[3] = {}, r = {}; RValue* aa[3]; double v[3] = {(double)*(int*)((char*)p + 0x78), (double)c.id, 0};
        for (int i = 0; i < 3; i++) { a[i].kind = VALUE_REAL; a[i].real = v[i]; aa[i] = &a[i]; }
        learn(p, p, &r, 3, aa); FreeValue(&r);
        Log("companion %d learned with class %d", c.id, c.main);
    }
}

void InjectClasses() {
    LoadSpriteIds();
    if (!DefineClass(kClasses[0])) { Log("Magical Girl unavailable -> whole tree disabled"); return; }
    for (size_t i = 1; i < sizeof kClasses / sizeof *kClasses; i++) DefineClass(kClasses[i]);
    DefineRacePassives(false);
    DefineCompanions(false);
    DefineGirlRace(false);
    if (GetFileAttributesA((g_modDir + "dump_classes.txt").c_str()) != INVALID_FILE_ATTRIBUTES) DumpClassTable();
    static bool fx; if (!fx) { fx = true; extern void FxInit(); { extern void FamiliarInit(); FamiliarInit(); } FxInit(); extern void TreeInit(); if (GetFileAttributesA((g_modDir + "notree.txt").c_str()) == INVALID_FILE_ATTRIBUTES) TreeInit(); }   // needs the sprite ids
}

// A save restores the ability table it was written with (older mod versions included): after loading,
// write our current definitions over the ids we own, then translate them again.
void ReinjectModData() {
    int n = 0;
    for (const ClassDef& c : kClasses) if (s_active[c.id]) { DefineClass(c, true); n++; }
    DefineRacePassives(true);
    DefineCompanions(true);
    if (s_girlRace) DefineGirlRace(true);
    extern void ApplyModTranslations(); ApplyModTranslations();
    Log("mod classes re-applied after load: %d", n);
}
// Called every frame: if a loaded save put old rows back over our ids, define them again.
// Witch / Half-Witch are drawn in the tree under their prerequisite (field 18), but they may be learned after
// ANY branch. They are hung under the first branch the player owns (Nanoha before any), so they always show
// one column after the branches; EligableForClass (main.cpp) accepts any branch and keeps them exclusive.
void* PlayerInst(); RValue* InstVar(void* inst, int slot);
static bool OwnsClass(void* p, int cls) {
    RValue* v = p ? InstVar(p, 485) : nullptr;
    if (!v || (v->kind & 0xFFFFFF) != VALUE_ARRAY || !v->arr) return false;
    for (int r = 0; r < v->arr->numRows; r++) {
        ArrayRow* row = &v->arr->rows[r];
        if (row->length > 0 && (row->arr[0].kind & 0xFFFFFF) == VALUE_REAL && (int)row->arr[0].real == cls) return true;
    }
    return false;
}
static void AnchorWitchClasses() {
    if (!s_active[C_WITCH] && !s_active[C_HALFWITCH]) return;
    static const int kBranches[] = {C_NANOHA, C_MADOKA, C_HOMURA, C_FATE, C_SAYAKA};
    int anchor = C_NANOHA; void* p = PlayerInst();
    for (int b : kBranches) if (s_active[b] && OwnsClass(p, b)) { anchor = b; break; }
    for (int c : {C_WITCH, C_HALFWITCH}) {
        if (!s_active[c] || (int)GGetReal(G_CLASS, 18, c) == anchor) continue;
        GSetReal(G_CLASS, 18, c, anchor);   // prerequisite only (drawn under Magical Girl by tree.cpp)
        DLog("class %d now drawn under branch %d", c, anchor);
    }
}
void ModDataGuard() {
    AnchorWitchClasses();
    { static int t; if (++t % 30 == 0) CompanionEnsure(PlayerInst()); }
    for (const AbilityDef& a : kAbils) {
        if (!s_modAbil[a.id]) continue;
        const char* k = GGetStr(G_ABIL, 0, a.id);
        if (!k || strcmp(k, a.key) != 0) { Log("ability %d holds '%s' (save data) -> re-applying mod rows", a.id, k ? k : "?"); ReinjectModData(); return; }
    }
}
void WatchRange(void* p, size_t n);
void WatchClassRow4() {}
