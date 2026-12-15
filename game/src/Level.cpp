#include "Level.h"

#include <sstream>

namespace game {

static std::string trim(const std::string& s) {
    std::size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

bool parseLevel(const std::string& text, LevelDef& out, std::string* err) {
    out = LevelDef{};
    std::istringstream in(text);
    std::string line;
    bool inMap = false;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!inMap) {
            const std::string t = trim(line);
            if (t.empty() || t[0] == '#') continue;                        // пустые строки и комментарии в шапке
            if (t == "---") { inMap = true; continue; }
            const auto colon = t.find(':');
            if (colon == std::string::npos) { if (err) *err = "Строка " + std::to_string(lineNo) + ": ожидалось «ключ: значение»"; return false; }
            const std::string key = trim(t.substr(0, colon)), val = trim(t.substr(colon + 1));
            if (key == "title") out.title = val;
            else if (key == "biome") out.biome = val;
            else if (key == "music") out.music = val;
            else if (key == "intro") out.intro = val;
            else if (key == "outro") out.outro = val;
            else if (key == "boss") out.boss = val;
            else if (key == "dark") out.dark = (val == "1" || val == "yes" || val == "да");
            else if (key.rfind("npc ", 0) == 0 && key.size() == 5) {
                // npc 1: спрайт диалог [auto]   — спрайт «-» означает невидимый триггер
                std::istringstream ls(val); NpcDef n; std::string flag;
                ls >> n.sprite >> n.dialog >> flag;
                n.autoTrigger = (flag == "auto");
                if (n.sprite.empty() || n.dialog.empty()) { if (err) *err = "Строка " + std::to_string(lineNo) + ": для npc нужны спрайт и диалог"; return false; }
                out.npcs[key[4]] = n;
            } else { if (err) *err = "Строка " + std::to_string(lineNo) + ": неизвестный параметр «" + key + "»"; return false; }
        } else {
            if (!line.empty()) out.rows.push_back(line);
        }
    }
    if (!inMap || out.rows.empty()) { if (err) *err = "В файле нет карты (после строки «---»)"; return false; }
    std::size_t w = 0;
    for (const auto& r : out.rows) w = std::max(w, r.size());
    if (w < 20 || out.rows.size() < 10 || w > 600 || out.rows.size() > 200) { if (err) *err = "Неподходящий размер карты"; return false; }
    for (auto& r : out.rows) r.resize(w, '.');
    int starts = 0, exits = 0;
    for (const auto& r : out.rows) for (char c : r) { if (c == '@') ++starts; if (c == '>') ++exits; }
    if (starts != 1) { if (err) *err = "На карте должен быть ровно один старт «@» (найдено " + std::to_string(starts) + ")"; return false; }
    if (exits < 1) { if (err) *err = "На карте нет выхода «>»"; return false; }
    for (const auto& r : out.rows) for (char c : r)
        if (c >= '1' && c <= '9' && !out.npcs.count(c)) { if (err) *err = std::string("На карте символ «") + c + "», но нет строки «npc " + c + ": ...»"; return false; }
    return true;
}

}  // namespace game
