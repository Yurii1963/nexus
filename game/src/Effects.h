// Визуальные эффекты: частицы, вспышки, тряска экрана, затемнение, темнота пещер.
#pragma once
#include "Common.h"

namespace game {

struct Particle { Vec2 pos, vel; float life, maxLife; Color color; int size; float gravity; };

class Effects {
public:
    void burst(Vec2 pos, int count, Color c, float speed = 60, float life = 0.5f, float gravity = 120, int size = 2);
    void ring(Vec2 pos, float maxRadius, Color c, float life = 0.45f);          // расходящееся кольцо света (Спалах)
    void shake(float amount) { shake_ = std::max(shake_, amount); }
    void update(float dt);
    Vec2 shakeOffset() const;
    void draw(Image& frame, Vec2 camTopLeft) const;
    void clear() { particles_.clear(); rings_.clear(); shake_ = 0; }
    // затемнение экрана: 0 — нет, 1 — полностью чёрный
    float fade = 0;
private:
    struct Ring { Vec2 pos; float r = 0, maxR, t = 0, life; Color c; };
    std::vector<Particle> particles_;
    std::vector<Ring> rings_;
    float shake_ = 0, time_ = 0;
};

/// Затемняет всё, кроме круга вокруг точки (пещеры). Внутри radius — светло, до radius+soft — плавный переход.
void applyDarkness(Image& frame, Vec2 centerOnScreen, float radius, float soft, float darkness);

}  // namespace game
