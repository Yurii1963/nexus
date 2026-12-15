// Перевіряє всі рівні й діалоги в game/assets: чи парсяться, чи існують посилання на діалоги та спрайти.
#include <cstdio>
#include <set>

#include "Assets.h"
#include "Dialogue.h"
#include "Level.h"

using namespace game;

static int failures = 0;
#define CHECK(c, msg) do { if (!(c)) { ++failures; std::printf("FAIL: %s  [%s]\n", msg, #c); } } while (0)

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
