// DredMod: apply translations for mod classes/abilities.
// The vanilla LoadLanguageFiles only walks the vanilla id range, so after it runs we read
// <LanguagePath>Class_Strings.ini / Ability_Strings.ini ourselves (UTF-8, '#' = newline) and fill
// name/description(/rank texts) of our ids. Missing file/section -> the English defaults stay.
#include "gml.h"
#include <stdio.h>
#include <string>
#include <map>

enum { G_ABIL = 20, G_CLASS = 35, G_LANGPATH = 83 };
RValue* GlobalSlot(int slot);
bool ModClassActive(int id);
bool IsModAbility(int id);

typedef std::map<std::string, std::map<std::string, std::string>> Ini;
// The game wraps tooltips only at spaces: a long run of CJK text without one overflows the box. Give it break
// points: a space after CJK punctuation, and one at least every 13 CJK characters.
static std::string AddBreaks(const std::string& v) {
    static const char* punct[] = {"\xEF\xBC\x8C", "\xE3\x80\x82", "\xEF\xBC\x9A", "\xEF\xBC\x9B", "\xEF\xBC\x89", "\xE3\x80\x81", "\xEF\xBC\x81"};   // ，。：；）、！
    std::string out; int run = 0;
    for (size_t i = 0; i < v.size();) {
        unsigned char c = (unsigned char)v[i];
        size_t len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        std::string ch = v.substr(i, len); i += len;
        if (ch == " " || ch == "#") { run = 0; out += ch; continue; }
        if (len >= 3 && run >= 13) { out += ' '; run = 0; }
        out += ch;
        if (len >= 3) run++;
        bool p = false; for (auto q : punct) if (ch == q) p = true;
        if (p && i < v.size() && v[i] != ' ' && v[i] != '#') { out += ' '; run = 0; }
    }
    return out;
}
static Ini ParseIni(const std::string& path) {
    Ini ini;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return ini;
    std::string data; char buf[4096]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) data.append(buf, n);
    fclose(f);
    if (data.size() >= 3 && (unsigned char)data[0] == 0xEF) data.erase(0, 3);   // BOM
    std::string sec; size_t pos = 0;
    while (pos < data.size()) {
        size_t e = data.find('\n', pos); if (e == std::string::npos) e = data.size();
        std::string line = data.substr(pos, e - pos); pos = e + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty()) continue;
        if (line[0] == '[') { size_t c = line.find(']'); sec = line.substr(1, c == std::string::npos ? std::string::npos : c - 1); continue; }
        size_t eq = line.find('=');
        if (eq == std::string::npos || sec.empty()) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (v.size() >= 2 && v.front() == '"' && v.back() == '"') v = v.substr(1, v.size() - 2);
        ini[sec][k] = AddBreaks(v);   // '#' stays: it is the game's own line break
    }
    return ini;
}

static int Apply(const Ini& ini, int slot, int id, const char* keyField, const char* const* names, const int* fields, int nf) {
    const char* key = GGetStr(slot, 0, id);
    if (!key) return 0;
    auto it = ini.find(key);
    if (it == ini.end()) return 0;
    int n = 0;
    for (int i = 0; i < nf; i++) {
        auto kv = it->second.find(names[i]);
        if (kv != it->second.end()) { GSetStr(slot, fields[i], id, kv->second.c_str()); n++; }
    }
    (void)keyField;
    return n;
}

static std::map<std::string, std::string> s_ui;   // [DredModUI] of Class_Strings.ini
const char* ModText(const char* key, const char* fallback) {
    auto it = s_ui.find(key);
    return it == s_ui.end() ? fallback : it->second.c_str();
}
void ApplyModTranslations() {
    RValue* cur = GlobalSlot(47);   // CurrentLanguage (index into LanguagePath[])
    const char* path = (cur && (cur->kind & 0xFFFFFF) == VALUE_REAL) ? GGetStr(G_LANGPATH, 0, (int)cur->real) : nullptr;
    if (!path) { Log("LANG: LanguagePath[CurrentLanguage] unavailable -> English defaults"); return; }
    std::string dir = path;
    if (dir.size() < 2 || dir[1] != ':') { extern std::string g_modDir; dir = g_modDir + "..\\" + dir; }
    if (!dir.empty() && dir.back() != '\\' &&dir.back() != '/') dir += "\\";
    Ini cls = ParseIni(dir + "Class_Strings.ini"), abl = ParseIni(dir + "Ability_Strings.ini");
    s_ui.clear(); { auto u = cls.find("DredModUI"); if (u != cls.end()) s_ui = u->second; }
    static const char* cn[] = {"name", "description"}; static const int cf[] = {1, 3};
    static const char* an[] = {"name", "description", "rank1", "rank2", "rank3"}; static const int af[] = {1, 2, 3, 4, 5};
    int c = 0, a = 0;
    for (int id = 0; id < 256; id++) if (ModClassActive(id)) c += Apply(cls, G_CLASS, id, "", cn, cf, 2);
    for (int id = 0; id < 512; id++) if (IsModAbility(id)) a += Apply(abl, G_ABIL, id, "", an, af, 5);
    {   // companion (kit) classes: the HUD tooltip shows their name -> the main class's translated texts
        extern int CompanionMain(int cls);
        for (int id = 0; id < 256; id++) { int m = CompanionMain(id); if (m < 0) continue;
            for (int f : {1, 3}) { const char* t = GGetStr(G_CLASS, f, m); if (t) { std::string v = t; GSetStr(G_CLASS, f, id, v.c_str()); } } }
    }
    Log("LANG: '%s' -> %d class strings, %d ability strings", dir.c_str(), c, a);
    { extern void AdvDescReset(); AdvDescReset(); extern void GirlRaceTexts(); GirlRaceTexts(); }
    { extern void BuffUiDefine(); BuffUiDefine(); }   // HUD buff names follow the language
}
