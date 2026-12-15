// Перевіряє всі рівні й діалоги в game/assets: чи парсяться, чи існують посилання на діалоги та спрайти.
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <set>
#include <vector>

#include "Assets.h"
#include "Dialogue.h"
#include "Level.h"

using namespace game;

static int failures = 0;
#define CHECK(c, msg) do { if (!(c)) { ++failures; std::printf("FAIL: %s  [%s]\n", msg, #c); } } while (0)

// ---- Проверка проходимости. Это приближённая модель прыжков героя (прыжок ≈ 4 клетки вверх, ≈ 5 клеток в длину).
// Она не заменяет живую игру, но ловит самые грубые ошибки карты (стена выше трёх клеток, слишком широкая яма).
static bool standable(const LevelDef& d, int x, int y) {
    if (x < 0 || y < 0 || x >= d.width() || y >= d.height() - 1) return false;
    return !d.solid(x, y) && d.at(x, y) != '^' && d.solid(x, y + 1) && d.at(x, y + 1) != '^';
}
static bool canMove(const LevelDef& d, int x, int y, int x2, int y2) {
    const int dx = std::abs(x2 - x), up = y - y2;
    if (dx == 0) return up <= 3 && up >= -20;
    if (up > 3) return false;
    const int maxDx = up >= 2 ? 4 : (up >= 0 ? 5 : std::min(8, 5 - up));
    if (dx > maxDx) return false;
    const int r0 = std::min(y, y2);
    for (int xm = std::min(x, x2) + 1; xm < std::max(x, x2); ++xm) if (d.solid(xm, r0) || d.solid(xm, r0 - 1)) return false;
    return true;
}
static std::set<std::pair<int, int>> reachable(const LevelDef& d) {
    std::set<std::pair<int, int>> seen;
    std::vector<std::pair<int, int>> q;
    for (int y = 0; y < d.height(); ++y) for (int x = 0; x < d.width(); ++x) if (d.at(x, y) == '@') { q.push_back({x, y}); seen.insert({x, y}); }
    while (!q.empty()) {
        const auto [x, y] = q.back(); q.pop_back();
        for (int x2 = std::max(0, x - 8); x2 <= std::min(d.width() - 1, x + 8); ++x2)
            for (int y2 = std::max(0, y - 3); y2 < d.height(); ++y2)
                if (!seen.count({x2, y2}) && standable(d, x2, y2) && canMove(d, x, y, x2, y2)) { seen.insert({x2, y2}); q.push_back({x2, y2}); }
    }
    return seen;
}

int main() {
    Assets a;
    std::string err;
    CHECK(a.load(GAME_ASSETS_DIR, &err), "ресурси завантажуються");

    bool ok = false;
    const std::string dtext = a.readText("dialogs/dialogs.txt", &ok);
    CHECK(ok, "є файл діалогів");
    std::map<std::string, DialogueScript> dialogs;
    CHECK(parseDialogues(dtext, dialogs, &err), err.c_str());
    for (const auto& kv : dialogs)
        for (const auto& it : kv.second) {
            for (const auto& c : it.choices) CHECK(c.next.empty() || dialogs.count(c.next), (kv.first + ": вибір веде в невідомий діалог " + c.next).c_str());
            if (!it.isChoice && it.command.empty()) CHECK(a.characters.count(it.line.speaker), (kv.first + ": немає персонажа " + it.line.speaker).c_str());
        }

    int levels = 0;
    for (int i = 1; i <= 10; ++i) {
        char name[64]; std::snprintf(name, sizeof(name), "levels/level%02d.txt", i);
        if (!a.exists(name)) continue;
        ++levels;
        LevelDef def;
        CHECK(parseLevel(a.readText(name), def, &err), (std::string(name) + ": " + err).c_str());
        CHECK(a.exists("tiles/" + def.biome + ".png"), (std::string(name) + ": немає тайлсету біому " + def.biome).c_str());
        CHECK(a.exists("backgrounds/" + def.biome + "_0.png"), "є фон біому");
        for (const std::string& d : {def.intro, def.outro}) if (!d.empty()) CHECK(dialogs.count(d), (std::string(name) + ": немає діалогу " + d).c_str());
        {
            const auto seen = reachable(def);
            bool exitOk = false, shardOk = true;
            for (int y = 0; y < def.height(); ++y) for (int x = 0; x < def.width(); ++x) {
                const char c = def.at(x, y);
                if (c == '>' && seen.count({x, y})) exitOk = true;
                if ((c == 'L' || c == 'B') && !seen.count({x, y})) shardOk = false;
            }
            CHECK(exitOk, (std::string(name) + ": от старта нельзя дойти до выхода").c_str());
            CHECK(shardOk, (std::string(name) + ": осколок или босс недостижимы").c_str());
        }
        for (const auto& kv : def.npcs) {
            CHECK(dialogs.count(kv.second.dialog), (std::string(name) + ": немає діалогу " + kv.second.dialog).c_str());
            if (kv.second.sprite != "-") CHECK(a.sheet(kv.second.sprite) != nullptr, (std::string(name) + ": немає спрайта " + kv.second.sprite).c_str());
        }
    }
    CHECK(levels >= 1, "є хоча б один рівень");
    for (const char* s : {"hero", "slime", "bat", "ghost", "bolt", "spark", "shard", "orb", "heart", "spike", "flag", "door", "firefly"})
        CHECK(a.sheet(s) != nullptr, (std::string("спрайт ") + s).c_str());

    std::printf("%s: %d рівнів, %zu діалогів\n", failures ? "ПРОВАЛ" : "OK", levels, dialogs.size());
    return failures ? 1 : 0;
}
