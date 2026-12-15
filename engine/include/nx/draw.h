#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "nx/game2d.h"
#include "nx/image.h"

namespace nx {

/// Заливка прямоугольника с учётом прозрачности цвета (a < 255 — полупрозрачно). Выход за границы безопасен.
void fillRect(Image& dst, int x, int y, int w, int h, Color c);
/// Копирует часть картинки (srcRect) в dst с наложением. scale — целое увеличение (1, 2, 3…). tint умножает цвет и прозрачность.
void blit(Image& dst, const Image& src, IRect srcRect, int dx, int dy, bool flipX = false, Color tint = {255, 255, 255, 255}, int scale = 1);
/// Картинка целиком, повторяющаяся по горизонтали (для фонов с прокруткой). offsetX — сдвиг в пикселях.
void blitTiledX(Image& dst, const Image& src, int offsetX, int dy, Color tint = {255, 255, 255, 255});

/// Растровый шрифт: PNG-атлас + JSON (см. tools/make_font.py). Понимает UTF-8, в том числе кириллицу.
struct BitmapFont {
    Image atlas;
    int cellW = 8, cellH = 12, columns = 16, lineHeight = 12;
    std::unordered_map<char32_t, int> index;      ///< символ → номер ячейки
    std::vector<int> advance;                     ///< ширина символа при печати
    int glyphIndex(char32_t c) const;
    int charAdvance(char32_t c) const;
};
bool parseFont(const std::string& json, const Image& atlas, BitmapFont& out, std::string* err = nullptr);
bool loadFont(const std::string& jsonPath, BitmapFont& out, std::string* err = nullptr);

std::vector<char32_t> decodeUtf8(const std::string& s);
std::string encodeUtf8(const std::vector<char32_t>& v);
int measureText(const BitmapFont& f, const std::string& utf8);
/// Рисует одну строку (без переноса). Возвращает x после последнего символа.
int drawText(Image& dst, const BitmapFont& f, int x, int y, const std::string& utf8, Color c, bool shadow = false);
/// Текст, увеличенный в scale раз (заголовки). Возвращает ширину результата.
int drawTextScaled(Image& dst, const BitmapFont& f, int x, int y, const std::string& utf8, Color c, int scale, bool shadow = true);
/// Разбивает текст на строки по словам, чтобы каждая влезала в maxWidth. '\n' — принудительный перенос.
std::vector<std::string> wrapText(const BitmapFont& f, const std::string& utf8, int maxWidth);

}  // namespace nx
