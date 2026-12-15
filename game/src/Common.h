// Общие подключения и константы игры «Маяк на краю тумана».
// Игра написана поверх движка NEXUS Engine (папка engine/). Здесь — только игровая логика.
#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "nx/app.h"
#include "nx/audio.h"
#include "nx/draw.h"
#include "nx/game2d.h"
#include "nx/json.h"

namespace game {
using namespace nx;

constexpr int kViewW = 480, kViewH = 270;   // размер кадра игры в пикселях (окно растягивает его)
constexpr int kTile = 16;                   // размер плитки карты

inline float sign(float v) { return v > 0 ? 1.f : (v < 0 ? -1.f : 0.f); }
}  // namespace game
