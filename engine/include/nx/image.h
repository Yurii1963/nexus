#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace nx {

struct Color { std::uint8_t r = 0, g = 0, b = 0, a = 255; };

/// RGBA, 8 бит на канал, НЕпремультиплицированный.
struct Image {
    int w = 0, h = 0;
    std::vector<std::uint8_t> px;   // w*h*4
    Image() = default;
    Image(int w_, int h_, Color fill = {0, 0, 0, 0});
    bool empty() const { return w <= 0 || h <= 0; }
    Color get(int x, int y) const;
    void set(int x, int y, Color c);
    /// Обычное «source over» наложение пикселя.
    void blend(int x, int y, Color c);
};

/// Декодер PNG: 8/16 бит, серый/RGB/палитра/с альфой, без чересстрочности. false + текст ошибки при сбое.
bool decodePng(const std::vector<std::uint8_t>& data, Image& out, std::string* err = nullptr);
bool loadPng(const std::string& path, Image& out, std::string* err = nullptr);
/// Кодер PNG (без сжатия — просто и надёжно).
std::vector<std::uint8_t> encodePng(const Image& img);
bool savePng(const std::string& path, const Image& img);

std::vector<std::uint8_t> readFile(const std::string& path, bool* ok = nullptr);
bool writeFile(const std::string& path, const std::vector<std::uint8_t>& d);

}  // namespace nx
