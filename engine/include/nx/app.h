#pragma once
#include <functional>
#include <memory>
#include <string>

#include "nx/image.h"

namespace nx {

/// Коды клавиш совпадают с виртуальными кодами Windows (буквы — заглавные ASCII).
namespace Key {
enum : int { Left = 0x25, Up = 0x26, Right = 0x27, Down = 0x28, Space = 0x20, Escape = 0x1B, Enter = 0x0D, Shift = 0x10, Ctrl = 0x11,
             A = 'A', D = 'D', S = 'S', W = 'W', E = 'E', Q = 'Q', R = 'R', F = 'F', Z = 'Z', X = 'X', C = 'C' };
}

struct Input {
    bool down[256] = {};
    bool pressedNow[256] = {};            ///< нажата именно в этом кадре
    int mouseX = 0, mouseY = 0;           ///< в пикселях кадра (не окна)
    bool mouseDown[3] = {};
    bool isDown(int k) const { return k >= 0 && k < 256 && down[k]; }
    bool pressed(int k) const { return k >= 0 && k < 256 && pressedNow[k]; }
};

struct AppConfig {
    std::string title = "NEXUS Engine";
    int width = 320, height = 180;        ///< размер кадра рендера
    int windowScale = 3;                  ///< во сколько раз растянуть кадр в окне
    float fixedStep = 1.f / 60.f;         ///< шаг логики и физики
    int maxFrames = 0;                    ///< >0 — остановиться после N кадров (для тестов и скриншотов)
};

/// Игровой цикл с фиксированным шагом логики. На Windows открывает окно; на других системах работает без окна
/// (headless) до maxFrames — так игру можно прогнать в тестах. Возвращает число выполненных шагов логики.
int runApp(const AppConfig& cfg, const std::function<void(float dt, const Input&)>& update, const std::function<void(Image& frame)>& draw);

}  // namespace nx
