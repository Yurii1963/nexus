// 3D-демо (программный рендер): пол, кубы-платформы, шар, герой-куб с физикой и камерой сзади.
// Управление: WASD — ходьба, Пробел — прыжок, ←/→ — поворот камеры. Esc — выход.
// Параметры: --shot файл.png [--frames N]  — прогнать без окна и сохранить кадр;  --obj модель.obj — добавить свою модель.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "nx/app.h"
#include "nx/game3d.h"

using namespace nx;

static Entity addBox(Registry& w, Vec3 pos, Vec3 size, Color col, bool solid = true) {
    const Entity e = w.create();
    Transform3D t; t.pos = pos; t.scale = size;
    w.add<Transform3D>(e, t);
    MeshRenderer mr; mr.mesh = Mesh::cube(1); mr.color = col;
    w.add<MeshRenderer>(e, mr);
    if (solid) { Box3D b; b.half = {0.5f, 0.5f, 0.5f}; w.add<Box3D>(e, b); }
    return e;
}

int main(int argc, char** argv) {
    std::string shot, obj; int frames = 0;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!std::strcmp(argv[i], "--frames") && i + 1 < argc) frames = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--obj") && i + 1 < argc) obj = argv[++i];
    }
    Registry w;
    addBox(w, {0, -0.5f, 0}, {40, 1, 40}, {90, 140, 90, 255});                 // пол
    addBox(w, {3, 0.75f, -2}, {2, 1.5f, 2}, {200, 120, 60, 255});
    addBox(w, {-3, 1.5f, -5}, {3, 3, 2}, {120, 120, 200, 255});
    addBox(w, {0, 0.4f, -8}, {6, 0.8f, 1}, {200, 80, 80, 255});
    const Entity ball = w.create();
    { Transform3D t; t.pos = {-2, 0.5f, 1}; w.add<Transform3D>(ball, t); MeshRenderer m; m.mesh = Mesh::sphere(0.5f); m.color = {240, 220, 80, 255}; w.add<MeshRenderer>(ball, m); }
    if (!obj.empty()) {
        std::string err; auto mesh = Mesh::loadObj(obj, &err);
        if (!mesh) { std::fprintf(stderr, "OBJ: %s\n", err.c_str()); return 1; }
        const Entity e = w.create(); Transform3D t; t.pos = {5, 1, 2}; w.add<Transform3D>(e, t); MeshRenderer m; m.mesh = mesh; m.color = {220, 220, 230, 255}; w.add<MeshRenderer>(e, m);
    }
    const Entity hero = addBox(w, {0, 3, 4}, {0.8f, 1.6f, 0.8f}, {70, 130, 230, 255}, false);
    { Box3D b; b.half = {0.5f, 0.5f, 0.5f}; w.add<Box3D>(hero, b); w.add<Body3D>(hero); }

    PhysicsWorld3D phys;
    Camera3D cam;
    float camYaw = 0, t = 0;
    AppConfig cfg; cfg.title = "NEXUS Engine — 3D демо"; cfg.width = 320; cfg.height = 180; cfg.windowScale = 3;
    cfg.maxFrames = shot.empty() ? 0 : (frames > 0 ? frames : 150);
    const bool script = !shot.empty();

    runApp(cfg,
        [&](float dt, const Input& in) {
            t += dt;
            if (in.isDown(Key::Left)) camYaw += 1.8f * dt;
            if (in.isDown(Key::Right)) camYaw -= 1.8f * dt;
            Body3D& b = *w.get<Body3D>(hero);
            float fx = (in.isDown(Key::W) ? 1.f : 0.f) - (in.isDown(Key::S) ? 1.f : 0.f), sx = (in.isDown(Key::D) ? 1.f : 0.f) - (in.isDown(Key::A) ? 1.f : 0.f);
            if (script) { fx = 1; sx = 0.4f; camYaw = 0.5f * std::sin(t); }
            const Vec3 fwd{-std::sin(camYaw), 0, -std::cos(camYaw)}, right{std::cos(camYaw), 0, -std::sin(camYaw)};
            const Vec3 v = fwd * fx + right * sx;
            b.vel.x = v.x * 4.f; b.vel.z = v.z * 4.f;
            if ((in.pressed(Key::Space) || (script && int(t * 1.5f) != int((t - dt) * 1.5f))) && b.onGround) b.vel.y = 6.5f;
            phys.step(w, dt);
            w.get<Transform3D>(ball)->rotation.y += dt;
            const Vec3 hp = w.get<Transform3D>(hero)->pos;
            const Vec3 back{std::sin(camYaw), 0, std::cos(camYaw)};
            cam.target = hp + Vec3{0, 0.8f, 0};
            cam.pos = hp + back * 7.f + Vec3{0, 3.5f, 0};
            if (in.pressed(Key::Escape)) std::exit(0);
        },
        [&](Image& frame) { renderScene3D(w, frame, cam); });

    if (!shot.empty()) {
        Image frame(cfg.width, cfg.height);
        renderScene3D(w, frame, cam);
        if (!savePng(shot, frame)) { std::fprintf(stderr, "Не удалось записать %s\n", shot.c_str()); return 1; }
        const Vec3 p = w.get<Transform3D>(hero)->pos;
        std::printf("Кадр сохранён: %s (герой: %.2f %.2f %.2f)\n", shot.c_str(), p.x, p.y, p.z);
    }
    return 0;
}
