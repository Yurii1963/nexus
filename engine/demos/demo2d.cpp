// Платформер-демо: тайловая карта, анимированный герой, монеты-триггеры, звук.
// Управление: ← → (или A/D), Пробел — прыжок. Esc — выход.
// Параметры: --shot файл.png [--frames N]  — без окна прогнать игру и сохранить кадр;
//            --sheet файл.json              — взять героя из экспорта NEXUS Studio («Экспорт для игры»).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "nx/app.h"
#include "nx/audio.h"
#include "nx/game2d.h"

using namespace nx;

// Процедурная графика, чтобы демо работало без внешних файлов.
static std::shared_ptr<Image> makeTileset() {
    auto im = std::make_shared<Image>(32, 16, Color{0, 0, 0, 0});
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            im->set(x, y, (x + y) % 5 == 0 ? Color{110, 78, 50, 255} : Color{130, 92, 60, 255});                                  // плитка 0: земля
            im->set(16 + x, y, y < 4 ? Color{80, 180, 80, 255} : ((x + y) % 5 == 0 ? Color{110, 78, 50, 255} : Color{130, 92, 60, 255}));  // плитка 1: трава
        }
    return im;
}
static std::shared_ptr<SpriteSheet> makeHeroSheet() {
    auto s = std::make_shared<SpriteSheet>();
    s->image = std::make_shared<Image>(16 * 6, 24, Color{0, 0, 0, 0});
    for (int f = 0; f < 6; ++f) {
        const int bob = (f < 2) ? f : 0, leg = (f >= 2) ? (f % 2) * 3 : 0;
        for (int y = 0; y < 24; ++y)
            for (int x = 0; x < 16; ++x) {
                Color c{0, 0, 0, 0};
                if (y >= 4 + bob && y < 18 && x >= 3 && x < 13) c = {70, 110, 220, 255};          // тело
                if (y >= 4 + bob && y < 9 + bob && x >= 4 && x < 12) c = {250, 215, 180, 255};   // голова
                if ((y == 6 + bob) && (x == 7 || x == 10)) c = {20, 20, 30, 255};                 // глаза
                if (y >= 18 && y < 24 && ((x >= 4 + leg && x < 7 + leg) || (x >= 9 - leg && x < 12 - leg))) c = {40, 50, 90, 255};   // ноги
                s->image->set(f * 16 + x, y, c);
            }
        s->frames.push_back({{f * 16, 0, 16, 24}, f < 2 ? 400 : 110});
    }
    s->clips = {{"idle", 0, 1, true}, {"run", 2, 5, true}};
    s->pivot = {8, 22};
    return s;
}

int main(int argc, char** argv) {
    std::string shot, sheetPath;
    int frames = 0;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!std::strcmp(argv[i], "--frames") && i + 1 < argc) frames = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--sheet") && i + 1 < argc) sheetPath = argv[++i];
    }
    Registry world;

    // карта 40×12: земля внизу, несколько платформ
    auto map = std::make_shared<TileMap>();
    map->w = 40; map->h = 12; map->tileSize = 16; map->columns = 2; map->tileset = makeTileset(); map->solidIds = {0, 1};
    map->tiles.assign(std::size_t(map->w) * map->h, -1);
    for (int x = 0; x < map->w; ++x) { map->tiles[std::size_t(10) * map->w + x] = 1; map->tiles[std::size_t(11) * map->w + x] = 0; }
    for (int x = 8; x < 12; ++x) map->tiles[std::size_t(7) * map->w + x] = 1;
    for (int x = 16; x < 21; ++x) map->tiles[std::size_t(5) * map->w + x] = 1;
    for (int y = 6; y < 10; ++y) map->tiles[std::size_t(y) * map->w + 26] = 0;
    world.add<TileMapRef>(world.create(), map);

    std::shared_ptr<SpriteSheet> sheet;
    if (!sheetPath.empty()) { std::string err; sheet = loadSpriteSheet(sheetPath, &err); if (!sheet) { std::fprintf(stderr, "Не удалось загрузить %s: %s\n", sheetPath.c_str(), err.c_str()); return 1; } }
    else sheet = makeHeroSheet();

    const Entity hero = world.create();
    world.add<Transform2D>(hero, Vec2{40, 100});
    world.add<Sprite>(hero); world.get<Sprite>(hero)->layer = 10;
    Animator& an = world.add<Animator>(hero); an.sheet = sheet;
    world.add<Body2D>(hero);
    Collider2D hc; hc.half = {5, 10}; hc.offset = {0, -10};
    world.add<Collider2D>(hero, hc);

    auto coinImg = std::make_shared<Image>(8, 8, Color{0, 0, 0, 0});
    for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) if ((x - 3.5f) * (x - 3.5f) + (y - 3.5f) * (y - 3.5f) < 14) coinImg->set(x, y, {255, 210, 40, 255});
    int coinsLeft = 0;
    for (Vec2 p : {Vec2{150, 110}, Vec2{170, 70}, Vec2{200, 70}, Vec2{300, 150}}) {
        const Entity c = world.create();
        world.add<Transform2D>(c, p);
        Sprite s; s.tex = coinImg; s.src = {0, 0, 8, 8}; s.pivot = {4, 4}; s.layer = 5;
        world.add<Sprite>(c, s);
        Collider2D cc; cc.half = {4, 4}; cc.trigger = true;
        world.add<Collider2D>(c, cc);
        ++coinsLeft;
    }

    AudioMixer mixer;
    AudioOutput out(mixer);
    out.start();
    auto sJump = AudioClip::tone(300, 0.15f, AudioClip::Wave::Square, 0.25f, 500);
    auto sCoin = AudioClip::tone(880, 0.12f, AudioClip::Wave::Triangle, 0.35f, 600);

    PhysicsWorld2D physics;
    Camera2D cam; cam.zoom = 1;
    float t = 0;
    AppConfig cfg; cfg.title = "NEXUS Engine — 2D демо"; cfg.width = 320; cfg.height = 180; cfg.maxFrames = shot.empty() ? 0 : (frames > 0 ? frames : 120);

    const int steps = runApp(cfg,
        [&](float dt, const Input& in) {
            t += dt;
            Body2D& b = *world.get<Body2D>(hero);
            const float dir = (in.isDown(Key::Right) || in.isDown(Key::D) ? 1.f : 0.f) - (in.isDown(Key::Left) || in.isDown(Key::A) ? 1.f : 0.f);
            // в режиме скриншота «играем» по сценарию: бежим вправо и прыгаем
            const bool script = !shot.empty();
            const float move = script ? 1.f : dir;
            b.vel.x = move * 90.f;
            if ((in.pressed(Key::Space) || (script && int(t * 2) != int((t - dt) * 2) && int(t * 2) % 2 == 0)) && b.onGround) { b.vel.y = -330; mixer.play(sJump); }
            Animator& a = *world.get<Animator>(hero);
            a.play(std::abs(b.vel.x) > 1 ? "run" : "idle");
            world.get<Sprite>(hero)->flipX = move < 0 || (move == 0 && world.get<Sprite>(hero)->flipX);
            physics.step(world, dt);
            for (const Contact& c : physics.contacts) {
                const Entity other = c.a == hero ? c.b : (c.b == hero ? c.a : kNullEntity);
                if (other != kNullEntity && c.trigger && world.has<Sprite>(other)) { world.destroy(other); --coinsLeft; mixer.play(sCoin); }
            }
            updateAnimators(world, dt);
            const Transform2D& ht = *world.get<Transform2D>(hero);
            cam.pos.x += (std::clamp(ht.pos.x, 160.f, 640.f - 160.f) - cam.pos.x) * 0.15f; cam.pos.y = 90;
            if (in.pressed(Key::Escape)) std::exit(0);
        },
        [&](Image& frame) { renderScene2D(world, frame, cam); });

    if (!shot.empty()) {
        Image frame(cfg.width, cfg.height);
        renderScene2D(world, frame, cam);
        if (!savePng(shot, frame)) { std::fprintf(stderr, "Не удалось записать %s\n", shot.c_str()); return 1; }
        std::printf("Кадр сохранён: %s (шагов логики: %d, монет осталось: %d)\n", shot.c_str(), steps, coinsLeft);
    }
    return 0;
}
