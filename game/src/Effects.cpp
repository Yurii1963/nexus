#include "Effects.h"

namespace game {

static float frand(float a, float b) {
    static unsigned s = 1234567u;
    s = s * 1664525u + 1013904223u;
    return a + (b - a) * float((s >> 8) & 0xFFFF) / 65535.f;
}

void Effects::burst(Vec2 pos, int count, Color c, float speed, float life, float gravity, int size) {
    for (int i = 0; i < count && particles_.size() < 600; ++i) {
        const float a = frand(0, 6.2831853f), v = frand(0.3f, 1.f) * speed;
        particles_.push_back({pos, {std::cos(a) * v, std::sin(a) * v - speed * 0.3f}, life * frand(0.6f, 1.f), life, c, size, gravity});
        particles_.back().maxLife = particles_.back().life;
    }
}
void Effects::ring(Vec2 pos, float maxR, Color c, float life) { rings_.push_back({pos, 0, maxR, 0, life, c}); }

void Effects::update(float dt) {
    time_ += dt;
    for (auto& p : particles_) { p.life -= dt; p.vel.y += p.gravity * dt; p.pos += p.vel * dt; }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [](const Particle& p) { return p.life <= 0; }), particles_.end());
    for (auto& r : rings_) { r.t += dt; r.r = r.maxR * std::min(1.f, r.t / r.life); }
    rings_.erase(std::remove_if(rings_.begin(), rings_.end(), [](const Ring& r) { return r.t >= r.life; }), rings_.end());
    shake_ = std::max(0.f, shake_ - dt * 20.f);
}

Vec2 Effects::shakeOffset() const {
    if (shake_ <= 0.05f) return {};
    return {std::sin(time_ * 91.f) * shake_, std::cos(time_ * 77.f) * shake_};
}

void Effects::draw(Image& frame, Vec2 cam) const {
    for (const auto& p : particles_) {
        Color c = p.color; c.a = std::uint8_t(255.f * std::clamp(p.life / p.maxLife, 0.f, 1.f));
        fillRect(frame, int(p.pos.x - cam.x), int(p.pos.y - cam.y), p.size, p.size, c);
    }
    for (const auto& r : rings_) {
        const float k = 1.f - r.t / r.life;
        const int cx = int(r.pos.x - cam.x), cy = int(r.pos.y - cam.y), R = int(r.r);
        const int x0 = std::max(0, cx - R - 2), x1 = std::min(frame.w - 1, cx + R + 2), y0 = std::max(0, cy - R - 2), y1 = std::min(frame.h - 1, cy + R + 2);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float d = std::sqrt(float((x - cx) * (x - cx) + (y - cy) * (y - cy)));
                const float edge = std::abs(d - float(R));
                if (edge < 2.5f) { Color c = r.c; c.a = std::uint8_t(c.a * k * (1.f - edge / 2.5f)); frame.blend(x, y, c); }
                else if (d < float(R)) { Color c = r.c; c.a = std::uint8_t(c.a * k * 0.18f); frame.blend(x, y, c); }
            }
    }
}

void applyDarkness(Image& frame, Vec2 center, float radius, float soft, float darkness) {
    for (int y = 0; y < frame.h; ++y)
        for (int x = 0; x < frame.w; ++x) {
            const float d = std::sqrt((x - center.x) * (x - center.x) + (y - center.y) * (y - center.y));
            const float k = std::clamp((d - radius) / std::max(1.f, soft), 0.f, 1.f) * darkness;
            if (k <= 0.f) continue;
            std::uint8_t* p = &frame.px[(std::size_t(y) * frame.w + x) * 4];
            const float m = 1.f - k;
            p[0] = std::uint8_t(p[0] * m); p[1] = std::uint8_t(p[1] * m); p[2] = std::uint8_t(p[2] * (m * 0.9f + 0.1f * 0.5f));
        }
}

}  // namespace game
