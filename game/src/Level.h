// Уровень: загрузка из текстового файла (assets/levels/levelNN.txt) и создание объектов в мире.
//
// Формат файла: сверху строки «ключ: значение», потом строка «---», потом карта из символов.
//   .  пусто        #  земля            p  парящая платформа     W  кирпич
//   ^  шипы         @  старт героя       >  выход (дверь)         F  чекпоинт
//   s  слизень      b  летучая мышь      g  привидение-стрелок    B  босс
//   c  искра        L  осколок света     o  сфера света           h  сердце
//   1..9  персонаж или триггер диалога (описан строкой «npc 1: ...» вверху)
#pragma once
#include "Assets.h"

namespace game {

struct NpcDef { std::string sprite, dialog; bool autoTrigger = false; };

struct LevelDef {
    std::string title, biome = "village", music, intro, outro, boss;
    bool dark = false;
    std::map<char, NpcDef> npcs;
    std::vector<std::string> rows;      // карта, все строки одной длины
    int width() const { return rows.empty() ? 0 : int(rows[0].size()); }
    int height() const { return int(rows.size()); }
    char at(int x, int y) const { return (y < 0 || y >= height() || x < 0 || x >= width()) ? '.' : rows[std::size_t(y)][std::size_t(x)]; }
    bool solid(int x, int y) const { const char c = at(x, y); return c == '#' || c == 'p' || c == 'W'; }
};

/// Разбор текста уровня. При ошибке возвращает false и пишет понятное сообщение.
bool parseLevel(const std::string& text, LevelDef& out, std::string* err = nullptr);

}  // namespace game
