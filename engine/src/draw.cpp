#include "nx/draw.h"

#include <algorithm>

#include "nx/json.h"

namespace nx {

void fillRect(Image& dst, int x, int y, int w, int h, Color c) {
    const int x0 = std::max(0, x), y0 = std::max(0, y), x1 = std::min(dst.w, x + w), y1 = std::min(dst.h, y + h);
    for (int yy = y0; yy < y1; ++yy)
        for (int xx = x0; xx < x1; ++xx) dst.blend(xx, yy, c);
}

void blit(Image& dst, const Image& src, IRect r, int dx, int dy, bool flipX, Color tint, int scale) {
    if (scale < 1) scale = 1;
    r.x = std::max(0, r.x); r.y = std::max(0, r.y);
    r.w = std::min(r.w, src.w - r.x); r.h = std::min(r.h, src.h - r.y);
    if (r.w <= 0 || r.h <= 0 || tint.a == 0) return;
    for (int y = 0; y < r.h; ++y) {
        const int oy = dy + y * scale;
        if (oy + scale <= 0 || oy >= dst.h) continue;
        for (int x = 0; x < r.w; ++x) {
            const int ox = dx + x * scale;
            if (ox + scale <= 0 || ox >= dst.w) continue;
            Color c = src.get(r.x + (flipX ? r.w - 1 - x : x), r.y + y);
            if (c.a == 0) continue;
            c.r = std::uint8_t(c.r * tint.r / 255); c.g = std::uint8_t(c.g * tint.g / 255); c.b = std::uint8_t(c.b * tint.b / 255); c.a = std::uint8_t(c.a * tint.a / 255);
            for (int sy = 0; sy < scale; ++sy)
                for (int sx = 0; sx < scale; ++sx) dst.blend(ox + sx, oy + sy, c);
        }
    }
}

void blitTiledX(Image& dst, const Image& src, int offsetX, int dy, Color tint) {
    if (src.w <= 0) return;
    int start = -(((offsetX % src.w) + src.w) % src.w);
    for (int x = start; x < dst.w; x += src.w) blit(dst, src, {0, 0, src.w, src.h}, x, dy, false, tint);
}

// ---------------------------------------------------------------- UTF-8
std::vector<char32_t> decodeUtf8(const std::string& s) {
    std::vector<char32_t> out;
    for (std::size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp; int n;
        if (c < 0x80) { cp = c; n = 1; }
        else if ((c >> 5) == 0x6) { cp = c & 0x1F; n = 2; }
        else if ((c >> 4) == 0xE) { cp = c & 0x0F; n = 3; }
        else if ((c >> 3) == 0x1E) { cp = c & 0x07; n = 4; }
        else { out.push_back(U'?'); ++i; continue; }
        if (i + std::size_t(n) > s.size()) { out.push_back(U'?'); break; }
        bool ok = true;
        for (int k = 1; k < n; ++k) { const unsigned char cc = static_cast<unsigned char>(s[i + std::size_t(k)]); if ((cc >> 6) != 0x2) { ok = false; break; } cp = (cp << 6) | (cc & 0x3F); }
        out.push_back(ok ? cp : U'?');
        i += ok ? std::size_t(n) : 1;
    }
    return out;
}
std::string encodeUtf8(const std::vector<char32_t>& v) {
    std::string s;
    for (char32_t c : v) {
        if (c < 0x80) s += char(c);
        else if (c < 0x800) { s += char(0xC0 | (c >> 6)); s += char(0x80 | (c & 63)); }
        else if (c < 0x10000) { s += char(0xE0 | (c >> 12)); s += char(0x80 | ((c >> 6) & 63)); s += char(0x80 | (c & 63)); }
        else { s += char(0xF0 | (c >> 18)); s += char(0x80 | ((c >> 12) & 63)); s += char(0x80 | ((c >> 6) & 63)); s += char(0x80 | (c & 63)); }
    }
    return s;
}

// ---------------------------------------------------------------- шрифт
int BitmapFont::glyphIndex(char32_t c) const {
    auto it = index.find(c);
    if (it != index.end()) return it->second;
    it = index.find(U'?');
    return it != index.end() ? it->second : -1;
}
int BitmapFont::charAdvance(char32_t c) const {
    const int i = glyphIndex(c);
    return i >= 0 && i < int(advance.size()) ? advance[std::size_t(i)] : cellW;
}

bool parseFont(const std::string& text, const Image& atlas, BitmapFont& f, std::string* err) {
    json::Value v;
    if (!json::parse(text, v, err)) return false;
    f = BitmapFont{};
    f.atlas = atlas;
    f.cellW = v["cellW"].integer(8); f.cellH = v["cellH"].integer(12);
    f.columns = std::max(1, v["columns"].integer(16));
    f.lineHeight = v["lineHeight"].integer(f.cellH);
    const std::vector<char32_t> chars = decodeUtf8(v["chars"].str());
    if (chars.empty() || f.cellW <= 0 || f.cellH <= 0) { if (err) *err = "Шрифт: пустой набор символов или неверный размер ячейки"; return false; }
    const int rows = (int(chars.size()) + f.columns - 1) / f.columns;
    if (atlas.w < f.columns * f.cellW || atlas.h < rows * f.cellH) { if (err) *err = "Шрифт: картинка меньше, чем описано в JSON"; return false; }
    for (std::size_t i = 0; i < chars.size(); ++i) {
        f.index[chars[i]] = int(i);
        f.advance.push_back(v["advance"][i].type == json::Value::Number ? v["advance"][i].integer() : f.cellW);
    }
    return true;
}
bool loadFont(const std::string& jsonPath, BitmapFont& out, std::string* err) {
    bool ok = false;
    const auto d = readFile(jsonPath, &ok);
    if (!ok) { if (err) *err = "Не удалось открыть " + jsonPath; return false; }
    const std::string text(d.begin(), d.end());
    json::Value v; if (!json::parse(text, v, err)) return false;
    const std::string img = v["image"].str();
    if (img.empty() || img.find("..") != std::string::npos) { if (err) *err = "Неверное имя картинки шрифта"; return false; }
    const auto sl = jsonPath.find_last_of("/\\");
    Image atlas;
    if (!loadPng((sl == std::string::npos ? std::string() : jsonPath.substr(0, sl + 1)) + img, atlas, err)) return false;
    return parseFont(text, atlas, out, err);
}

int measureText(const BitmapFont& f, const std::string& s) {
    int w = 0;
    for (char32_t c : decodeUtf8(s)) if (c != U'\n') w += f.charAdvance(c);
    return w;
}

int drawText(Image& dst, const BitmapFont& f, int x, int y, const std::string& s, Color col, bool shadow) {
    for (char32_t c : decodeUtf8(s)) {
        if (c == U'\n') continue;
        const int gi = f.glyphIndex(c);
        if (gi >= 0 && c != U' ') {
            const IRect r{(gi % f.columns) * f.cellW, (gi / f.columns) * f.cellH, f.cellW, f.cellH};
            if (shadow) blit(dst, f.atlas, r, x + 1, y + 1, false, {0, 0, 0, std::uint8_t(col.a * 200 / 255)});
            blit(dst, f.atlas, r, x, y, false, col);
        }
        x += f.charAdvance(c);
    }
    return x;
}

int drawTextScaled(Image& dst, const BitmapFont& f, int x, int y, const std::string& s, Color c, int scale, bool shadow) {
    const int w = measureText(f, s) + 2;
    if (w <= 2) return 0;
    Image tmp(w, f.cellH + 1, Color{0, 0, 0, 0});
    drawText(tmp, f, 0, 0, s, {255, 255, 255, 255});
    if (shadow) blit(dst, tmp, {0, 0, tmp.w, tmp.h}, x + scale, y + scale, false, {0, 0, 0, std::uint8_t(c.a * 200 / 255)}, scale);
    blit(dst, tmp, {0, 0, tmp.w, tmp.h}, x, y, false, c, scale);
    return w * scale;
}

std::vector<std::string> wrapText(const BitmapFont& f, const std::string& s, int maxW) {
    std::vector<std::string> lines;
    std::string cur, word;
    auto flushWord = [&] {
        if (word.empty()) return;
        const std::string cand = cur.empty() ? word : cur + " " + word;
        if (!cur.empty() && measureText(f, cand) > maxW) { lines.push_back(cur); cur = word; }
        else cur = cand;
        word.clear();
    };
    for (char ch : s) {
        if (ch == ' ') flushWord();
        else if (ch == '\n') { flushWord(); lines.push_back(cur); cur.clear(); }
        else word += ch;
    }
    flushWord();
    if (!cur.empty() || lines.empty()) lines.push_back(cur);
    return lines;
}

}  // namespace nx
