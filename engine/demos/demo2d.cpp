// Платформер-демо: герой с анимациями (idle, run, jump, fall, attack), поворот, удар мечом, враги-слизни,
// тайловая карта, монеты-триггеры, звук.
// Управление: ←/→ или A/D — бег (герой поворачивается), Пробел — прыжок, Z или X — удар мечом. Esc — выход.
// Параметры: --shot файл.png [--frames N]  — без окна прогнать игру по сценарию и сохранить кадр;
//            --sheet файл.json              — подставить своего героя из экспорта NEXUS Studio (клипы: idle, run, jump, fall, attack).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "nx/app.h"
#include "nx/audio.h"
#include "nx/game2d.h"
#include "hero_data.h"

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
    auto img = std::make_shared<Image>();
    if (!decodePng(std::vector<std::uint8_t>(nx_demo::kHeroPng, nx_demo::kHeroPng + nx_demo::kHeroPngSize), *img)) return nullptr;
    return parseSpriteSheet(nx_demo::kHeroJson, img);
}
static std::shared_ptr<Image> makeSlime() {
    auto im = std::make_shared<Image>(14, 9, Color{0, 0, 0, 0});
    for (int y = 0; y < 9; ++y)
        for (int x = 0; x < 14; ++x) {
            const float dx = (x - 6.5f) / 6.5f, dy = (y - 8.f) / 8.5f;
            if (dx * dx + dy * dy < 1.f && y >= 1) im->set(x, y, dx * dx + dy * dy > 0.72f ? Color{40, 130, 60, 255} : (y < 4 ? Color{140, 230, 130, 255} : Color{80, 200, 90, 255}));
        }
    for (int y = 4; y < 6; ++y) { im->set(4, y, {20, 40, 30, 255}); im->set(9, y, {20, 40, 30, 255}); }
    return im;
}

struct Enemy { int hp = 2; float dir = -1; float hurt = 0; float lastX = -1e9f; };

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

    // враги: слизни ходят туда-сюда и разворачиваются у стен
    auto slimeImg = makeSlime();
    auto spawnSlime = [&](float x, float y) {
        const Entity e = world.create();
        world.add<Transform2D>(e, Vec2{x, y});
        Sprite sp; sp.tex = slimeImg; sp.src = {0, 0, 14, 9}; sp.pivot = {7, 9}; sp.layer = 8;
        world.add<Sprite>(e, sp);
        world.add<Body2D>(e);
        Collider2D ec; ec.half = {6, 4}; ec.offset = {0, -4};
        world.add<Collider2D>(e, ec);
        world.add<Enemy>(e);
        return e;
    };
    for (Vec2 p : {Vec2{210, 120}, Vec2{250, 120}, Vec2{330, 120}, Vec2{480, 120}}) spawnSlime(p.x, p.y);

    AudioMixer mixer;
    AudioOutput out(mixer);
    out.start();
    auto sJump = AudioClip::tone(300, 0.15f, AudioClip::Wave::Square, 0.25f, 500);
    auto sCoin = AudioClip::tone(880, 0.12f, AudioClip::Wave::Triangle, 0.35f, 600);
    auto sSwing = AudioClip::tone(500, 0.10f, AudioClip::Wave::Noise, 0.18f);
    auto sHit = AudioClip::tone(180, 0.12f, AudioClip::Wave::Square, 0.3f, -80);
    auto sDie = AudioClip::tone(400, 0.25f, AudioClip::Wave::Triangle, 0.35f, -300);
    auto sHurt = AudioClip::tone(150, 0.2f, AudioClip::Wave::Square, 0.3f, -60);

    PhysicsWorld2D physics;
    Camera2D cam; cam.zoom = 1;
    float t = 0;
    int facing = 1, defeated = 0;
    float attackT = -1, invuln = 0, scriptDir = 1;
    std::vector<Entity> alreadyHit;
    constexpr float kAttackLen = 0.28f;        // 70 + 90 + 120 мс — длительность клипа attack
    AppConfig cfg; cfg.title = "NEXUS Engine — 2D демо"; cfg.width = 320; cfg.height = 180; cfg.maxFrames = shot.empty() ? 0 : (frames > 0 ? frames : 120);
    const bool script = !shot.empty();

    const int steps = runApp(cfg,
        [&](float dt, const Input& in) {
            t += dt;
            Body2D& b = *world.get<Body2D>(hero);
            Transform2D& ht = *world.get<Transform2D>(hero);
            Sprite& hs = *world.get<Sprite>(hero);
            Animator& a = *world.get<Animator>(hero);

            // ---- ввод (в режиме скриншота «играем» по сценарию)
            float move = (in.isDown(Key::Right) || in.isDown(Key::D) ? 1.f : 0.f) - (in.isDown(Key::Left) || in.isDown(Key::A) ? 1.f : 0.f);
            bool wantJump = in.pressed(Key::Space), wantAttack = in.pressed(Key::Z) || in.pressed(Key::X);
            if (script) {
                if (ht.pos.x > 380) scriptDir = -1; else if (ht.pos.x < 80) scriptDir = 1;
                move = scriptDir;
                wantJump = int(t * 0.4f) != int((t - dt) * 0.4f);             // изредка прыгаем
                world.each<Enemy, Transform2D>([&](Entity, Enemy&, Transform2D& et) {       // бьём, когда слизень в зоне меча
                    const float d = (et.pos.x - ht.pos.x) * float(facing);
                    if (d > 4 && d < 28 && std::abs(et.pos.y - ht.pos.y) < 12) wantAttack = true;
                });
            }

            // ---- движение и поворот
            if (move != 0) facing = move > 0 ? 1 : -1;
            b.vel.x = move * 90.f * (attackT >= 0 && b.onGround ? 0.35f : 1.f);
            if (wantJump && b.onGround) { b.vel.y = -330; mixer.play(sJump); }
            hs.flipX = facing < 0;

            // ---- удар
            if (wantAttack && attackT < 0) { attackT = 0; alreadyHit.clear(); a.play("attack", true); mixer.play(sSwing); }
            if (attackT >= 0) {
                attackT += dt;
                if (attackT >= 0.07f && attackT <= 0.2f) {                  // «активные» кадры удара: меч выставлен вперёд
                    const float cx = ht.pos.x + facing * 14.f, cy = ht.pos.y - 12.f;
                    world.each<Enemy, Transform2D, Collider2D>([&](Entity e, Enemy& en, Transform2D& et, Collider2D& ec) {
                        if (std::find(alreadyHit.begin(), alreadyHit.end(), e) != alreadyHit.end()) return;
                        const float ex = et.pos.x + ec.offset.x, ey = et.pos.y + ec.offset.y;
                        if (std::abs(ex - cx) < 12.f + ec.half.x && std::abs(ey - cy) < 10.f + ec.half.y) {
                            alreadyHit.push_back(e);
                            en.hp -= 1; en.hurt = 0.3f;
                            Body2D& eb = *world.get<Body2D>(e);
                            eb.vel = {facing * 130.f, -140.f};
                            mixer.play(en.hp <= 0 ? sDie : sHit);
                        }
                    });
                }
                if (attackT >= kAttackLen) attackT = -1;
            }

            // ---- враги
            world.each<Enemy, Body2D, Transform2D, Sprite>([&](Entity e, Enemy& en, Body2D& eb, Transform2D& et, Sprite& es) {
                if (en.hp <= 0 && en.hurt <= 0) { world.destroy(e); ++defeated; return; }
                en.hurt = std::max(0.f, en.hurt - dt);
                es.tint = en.hurt > 0 ? Color{255, 120, 120, 255} : Color{255, 255, 255, 255};
                if (en.hurt > 0) return;                                     // в отлёте управлять не даём
                if (eb.onGround && std::abs(et.pos.x - en.lastX) < 0.01f) en.dir = -en.dir;   // упёрся в стену — разворот
                en.lastX = et.pos.x;
                eb.vel.x = en.dir * 28.f;
                es.flipX = en.dir > 0;
            });

            // ---- анимация героя: удар важнее всего, затем воздух, бег, покой
            if (attackT < 0) {
                if (!b.onGround) a.play(b.vel.y < 0 ? "jump" : "fall");
                else a.play(std::abs(b.vel.x) > 1 ? "run" : "idle");
            }

            physics.step(world, dt);

            // ---- столкновения
            invuln = std::max(0.f, invuln - dt);
            hs.tint.a = (invuln > 0 && int(t * 20) % 2 == 0) ? 90 : 255;      // мигание после удара
            for (const Contact& c : physics.contacts) {
                const Entity other = c.a == hero ? c.b : (c.b == hero ? c.a : kNullEntity);
                if (other == kNullEntity) continue;
                if (c.trigger && !world.has<Enemy>(other) && world.has<Sprite>(other)) { world.destroy(other); --coinsLeft; mixer.play(sCoin); }
                else if (world.has<Enemy>(other) && invuln <= 0 && world.get<Enemy>(other)->hp > 0) {
                    invuln = 1.0f;
                    const float side = ht.pos.x < world.get<Transform2D>(other)->pos.x ? -1.f : 1.f;
                    b.vel = {side * 140.f, -170.f};
                    mixer.play(sHurt);
                }
            }
            updateAnimators(world, dt);
            cam.pos.x += (std::clamp(ht.pos.x, 160.f, 640.f - 160.f) - cam.pos.x) * 0.15f; cam.pos.y = 90;
            if (in.pressed(Key::Escape)) std::exit(0);
        },
        [&](Image& frame) { renderScene2D(world, frame, cam); });

    if (!shot.empty()) {
        Image frame(cfg.width, cfg.height);
        renderScene2D(world, frame, cam);
        if (!savePng(shot, frame)) { std::fprintf(stderr, "Не удалось записать %s\n", shot.c_str()); return 1; }
        std::printf("Кадр сохранён: %s (шагов логики: %d, монет осталось: %d, побеждено врагов: %d, герой смотрит %s)\n", shot.c_str(), steps, coinsLeft, defeated, facing > 0 ? "вправо" : "влево");
    }
    return 0;
}
