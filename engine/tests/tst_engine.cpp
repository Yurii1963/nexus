// Тесты NEXUS Engine. Без внешних библиотек: простой собственный раннер.
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "nx/app.h"
#include "nx/audio.h"
#include "nx/draw.h"
#include "nx/ecs.h"
#include "nx/game2d.h"
#include "nx/game3d.h"
#include "nx/image.h"
#include "nx/json.h"

using namespace nx;

static int g_fail = 0, g_checks = 0;
static std::string g_cur;
#define CHECK(c) do { ++g_checks; if (!(c)) { ++g_fail; std::printf("  FAIL %s: %s (строка %d)\n", g_cur.c_str(), #c, __LINE__); } } while (0)
#define NEAR(a, b, e) CHECK(std::abs(double(a) - double(b)) <= (e))
struct Case { const char* name; std::function<void()> fn; };
static std::vector<Case>& cases() { static std::vector<Case> v; return v; }
struct Reg { Reg(const char* n, std::function<void()> f) { cases().push_back({n, std::move(f)}); } };
#define TEST(name) static void name(); static Reg reg_##name(#name, name); static void name()

struct Pos { float x = 0, y = 0; };
struct Tag { int v = 0; };

// ================================================================= ECS
TEST(ecs_basic) {
    Registry r;
    const Entity a = r.create(), b = r.create();
    r.add<Pos>(a, 1.f, 2.f); r.add<Tag>(a, 7); r.add<Pos>(b, 3.f, 4.f);
    CHECK(r.has<Pos>(a) && r.has<Tag>(a) && !r.has<Tag>(b));
    CHECK(r.get<Pos>(b)->x == 3.f);
    int n = 0; r.each<Pos, Tag>([&](Entity e, Pos& p, Tag& t) { ++n; CHECK(e == a); CHECK(p.y == 2.f && t.v == 7); });
    CHECK(n == 1);
    r.each<Pos>([&](Entity, Pos& p) { ++n; p.x += 10; });
    CHECK(n == 3 && r.get<Pos>(a)->x == 11.f);
    r.remove<Tag>(a);
    CHECK(!r.has<Tag>(a) && r.count<Pos>() == 2);
}
TEST(ecs_destroy_and_generations) {
    Registry r;
    const Entity a = r.create(); r.add<Pos>(a, 5.f, 5.f);
    r.destroy(a);
    CHECK(!r.alive(a) && r.get<Pos>(a) == nullptr && r.count<Pos>() == 0);
    const Entity b = r.create();              // индекс переиспользован, поколение другое
    CHECK(entityIndex(a) == entityIndex(b) && a != b);
    CHECK(r.alive(b) && !r.alive(a));
    r.add<Pos>(b, 1.f, 1.f);
    CHECK(r.get<Pos>(a) == nullptr);          // старая ссылка не видит чужие данные
    r.destroy(a);                             // двойное/устаревшее уничтожение безопасно
    CHECK(r.alive(b));
}
TEST(ecs_destroy_inside_each) {
    Registry r;
    std::vector<Entity> es; for (int i = 0; i < 50; ++i) { es.push_back(r.create()); r.add<Pos>(es.back(), float(i), 0.f); }
    int seen = 0;
    r.each<Pos>([&](Entity e, Pos& p) { ++seen; if (int(p.x) % 2 == 0) r.destroy(e); });
    CHECK(seen == 50 && r.count<Pos>() == 25 && r.aliveCount() == 25);
    const Entity extra = r.create(); r.add<Pos>(extra, 99.f, 0.f);       // создание во время обхода тоже безопасно
    int seen2 = 0; r.each<Pos>([&](Entity, Pos&) { ++seen2; if (seen2 == 1) { const Entity x = r.create(); r.add<Pos>(x, 0.f, 0.f); } });
    CHECK(seen2 == 26);
}

// ================================================================= PNG
TEST(png_roundtrip) {
    Image im(5, 4);
    for (int y = 0; y < 4; ++y) for (int x = 0; x < 5; ++x) im.set(x, y, {std::uint8_t(x * 50), std::uint8_t(y * 60), std::uint8_t(x * y), std::uint8_t(255 - x * 10)});
    Image back; std::string err;
    CHECK(decodePng(encodePng(im), back, &err));
    CHECK(back.w == 5 && back.h == 4 && back.px == im.px);
}
TEST(png_decodes_compressed_with_filters) {
    Image im; std::string err;
    CHECK(loadPng(std::string(NX_TEST_DATA) + "/filters.png", im, &err));   // фильтры sub/up/paeth + сжатие zlib
    CHECK(im.w == 4 && im.h == 3);
    auto c = im.get(2, 0); CHECK(c.r == 0 && c.g == 0 && c.b == 255 && c.a == 255);
    c = im.get(3, 0); CHECK(c.r == 255 && c.a == 128);
    c = im.get(1, 1); CHECK(c.r == 40 && c.g == 50 && c.b == 60);
    c = im.get(3, 2); CHECK(c.r == 203 && c.g == 103 && c.b == 53);
}
TEST(png_decodes_dynamic_huffman_and_palette) {
    Image im; std::string err;
    CHECK(loadPng(std::string(NX_TEST_DATA) + "/gradient.png", im, &err));
    CHECK(im.w == 64 && im.h == 48);
    for (int y = 0; y < 48; y += 7) for (int x = 0; x < 64; x += 5) {
        const Color c = im.get(x, y);
        CHECK(c.r == (x * 4) % 256 && c.g == (y * 5) % 256 && c.b == ((x * y) / 3) % 256);
        CHECK(c.a == ((x + y) % 7 ? 255 : 90));
    }
    Image pal; CHECK(loadPng(std::string(NX_TEST_DATA) + "/palette.png", pal, &err));
    CHECK(pal.get(0, 0).r == 255 && pal.get(1, 0).g == 255 && pal.get(2, 0).b == 255 && pal.get(3, 0).r == 255);
}
TEST(png_rejects_garbage) {
    Image im; std::string err;
    CHECK(!decodePng({1, 2, 3}, im, &err) && !err.empty());
    auto good = encodePng(Image(4, 4, {1, 2, 3, 255}));
    auto cut = good; cut.resize(cut.size() / 2);
    CHECK(!decodePng(cut, im, &err));
    auto bad = good; bad[8 + 8 + 3] = 0xFF;   // ширина становится огромной
    CHECK(!decodePng(bad, im, &err));
    CHECK(!loadPng("/нет/такого.png", im, &err));
}

// ================================================================= JSON
TEST(json_parse) {
    json::Value v; std::string err;
    CHECK(json::parse(R"({"a":1,"b":[true,null,"x\nЖ"],"c":{"d":-2.5e1}})", v, &err));
    CHECK(v["a"].integer() == 1 && v["b"][0].boolean() && v["b"][2].str() == "x\n\xD0\x96" && v["c"]["d"].num() == -25.0);
    CHECK(v["нет"].integer(5) == 5 && v["b"][99].type == json::Value::Null);
    CHECK(!json::parse("{\"a\":", v, &err) && !err.empty());
    CHECK(!json::parse("[1,2] x", v, &err));
    CHECK(!json::parse(std::string(200, '['), v, &err));    // слишком глубокая вложенность не роняет программу
}

// ================================================================= спрайты и анимация
static const char* kSheetJson = R"({"generator":"NEXUS Studio","image":"x.png","sheetWidth":32,"sheetHeight":16,"cellWidth":16,"cellHeight":16,"fps":10,
 "pixelsPerUnit":16,"pivot":{"x":8,"y":15},
 "frames":[{"index":0,"x":0,"y":0,"w":16,"h":16,"durationMs":100,"clip":"idle"},{"index":1,"x":16,"y":0,"w":16,"h":16,"durationMs":200,"clip":"run"}],
 "clips":[{"name":"idle","from":0,"to":0,"loop":true,"durationMs":100},{"name":"run","from":1,"to":1,"loop":false,"durationMs":200}]})";
TEST(spritesheet_from_nexus_json) {
    std::string err;
    auto sheet = parseSpriteSheet(kSheetJson, std::make_shared<Image>(32, 16), &err);
    CHECK(sheet && sheet->frames.size() == 2 && sheet->clips.size() == 2);
    CHECK(sheet->clipIndex("run") == 1 && sheet->clipIndex("нет") == -1);
    CHECK(sheet->pivot.x == 8 && sheet->pixelsPerUnit == 16);
    CHECK(!parseSpriteSheet(kSheetJson, std::make_shared<Image>(16, 16), &err));    // кадр вне картинки
    CHECK(!parseSpriteSheet("{}", nullptr, &err));
}
TEST(animator_plays_loops_and_finishes) {
    Registry r;
    auto img = std::make_shared<Image>(48, 16);
    auto s = std::make_shared<SpriteSheet>(); s->image = img;
    s->frames = {{{0, 0, 16, 16}, 100}, {{16, 0, 16, 16}, 100}, {{32, 0, 16, 16}, 100}};
    s->clips = {{"loop", 0, 1, true}, {"once", 2, 2, false}};
    const Entity e = r.create(); r.add<Transform2D>(e); r.add<Sprite>(e); r.add<Animator>(e).sheet = s;
    auto src = [&] { return r.get<Sprite>(e)->src.x; };
    updateAnimators(r, 0.f); CHECK(src() == 0);
    updateAnimators(r, 0.12f); CHECK(src() == 16);
    updateAnimators(r, 0.10f); CHECK(src() == 0);            // зациклился
    r.get<Animator>(e)->play("once");
    updateAnimators(r, 5.f); CHECK(src() == 32 && r.get<Animator>(e)->finished);
    r.get<Animator>(e)->play("loop"); updateAnimators(r, 0.f); CHECK(src() == 0 && !r.get<Animator>(e)->finished);
}

// ================================================================= тайлы и физика 2D
static std::shared_ptr<TileMap> flatMap() {
    auto m = std::make_shared<TileMap>();
    m->w = 10; m->h = 6; m->tileSize = 16; m->solidIds = {0}; m->tiles.assign(60, -1);
    for (int x = 0; x < 10; ++x) m->tiles[std::size_t(5) * 10 + x] = 0;     // пол на y=80
    for (int y = 0; y < 5; ++y) m->tiles[std::size_t(y) * 10 + 8] = 0;       // стена на x=128
    return m;
}
TEST(tilemap_parse_and_solid) {
    std::string err;
    auto m = parseTileMap(R"({"width":2,"height":2,"tileSize":8,"columns":4,"solid":[1],"tiles":[0,1,-1,1]})", nullptr, &err);
    CHECK(m && m->isSolid(1, 0) && !m->isSolid(0, 0) && !m->isSolid(5, 5) && m->at(0, 1) == -1);
    CHECK(!parseTileMap(R"({"width":2,"height":2,"tiles":[0]})", nullptr, &err));
    CHECK(!parseTileMap(R"({"width":100000,"height":2,"tiles":[]})", nullptr, &err));
}
TEST(physics2d_lands_on_tiles_and_stops_at_wall) {
    Registry r; PhysicsWorld2D ph;
    r.add<TileMapRef>(r.create(), flatMap());
    const Entity e = r.create();
    r.add<Transform2D>(e, Vec2{40, 10}); r.add<Body2D>(e); Collider2D c; c.half = {5, 8}; c.offset = {0, -8}; r.add<Collider2D>(e, c);
    for (int i = 0; i < 120; ++i) ph.step(r, 1.f / 60);
    NEAR(r.get<Transform2D>(e)->pos.y, 80.f, 0.01);                    // встал ногами на пол
    CHECK(r.get<Body2D>(e)->onGround && r.get<Body2D>(e)->vel.y == 0);
    r.get<Body2D>(e)->vel.x = 300;
    for (int i = 0; i < 60; ++i) { r.get<Body2D>(e)->vel.x = 300; ph.step(r, 1.f / 60); }
    NEAR(r.get<Transform2D>(e)->pos.x + 5, 128.f, 0.01);               // упёрся в стену, не прошёл насквозь
}
TEST(physics2d_no_tunneling_at_high_speed) {
    Registry r; PhysicsWorld2D ph;
    r.add<TileMapRef>(r.create(), flatMap());
    const Entity e = r.create();
    r.add<Transform2D>(e, Vec2{40, 60}); Body2D b; b.vel.y = 1500; r.add<Body2D>(e, b); Collider2D c; c.half = {5, 8}; c.offset = {0, -8}; r.add<Collider2D>(e, c);
    ph.step(r, 0.1f);                                                  // за шаг проходит 150 px, пол тонкий (16 px)
    CHECK(r.get<Transform2D>(e)->pos.y <= 80.01f);
}
TEST(physics2d_triggers_and_layers) {
    Registry r; PhysicsWorld2D ph; ph.gravity = {0, 0};
    const Entity p = r.create(); r.add<Transform2D>(p, Vec2{0, 0}); r.add<Body2D>(p); Collider2D pc; pc.half = {5, 5}; r.add<Collider2D>(p, pc);
    const Entity t = r.create(); r.add<Transform2D>(t, Vec2{8, 0}); Collider2D tc; tc.half = {5, 5}; tc.trigger = true; r.add<Collider2D>(t, tc);
    ph.step(r, 0.016f);
    CHECK(ph.contacts.size() == 1 && ph.contacts[0].trigger);
    CHECK(r.get<Transform2D>(p)->pos.x == 0);                          // триггер не выталкивает
    r.get<Collider2D>(t)->layer = 2; r.get<Collider2D>(p)->mask = 1;   // слои не пересекаются
    ph.step(r, 0.016f); CHECK(ph.contacts.empty());
}
TEST(physics2d_solid_box_blocks_body) {
    Registry r; PhysicsWorld2D ph; ph.gravity = {0, 0};
    const Entity wall = r.create(); r.add<Transform2D>(wall, Vec2{50, 0}); Collider2D wc; wc.half = {5, 20}; r.add<Collider2D>(wall, wc);
    const Entity p = r.create(); r.add<Transform2D>(p, Vec2{0, 0}); Body2D b; b.vel.x = 100; r.add<Body2D>(p, b); Collider2D pc; pc.half = {5, 5}; r.add<Collider2D>(p, pc);
    for (int i = 0; i < 60; ++i) { r.get<Body2D>(p)->vel.x = 100; ph.step(r, 1.f / 60); }
    NEAR(r.get<Transform2D>(p)->pos.x, 40.f, 0.01);
}

// ================================================================= рендер 2D
TEST(render2d_sprite_flip_rotation_and_layers) {
    Registry r;
    auto tex = std::make_shared<Image>(4, 4, Color{0, 0, 0, 0});
    for (int y = 0; y < 4; ++y) { tex->set(0, y, {255, 0, 0, 255}); tex->set(1, y, {255, 0, 0, 255}); tex->set(2, y, {0, 0, 255, 255}); tex->set(3, y, {0, 0, 255, 255}); }   // слева красный, справа синий
    const Entity e = r.create(); r.add<Transform2D>(e, Vec2{20, 20});
    Sprite s; s.tex = tex; s.src = {0, 0, 4, 4}; s.pivot = {2, 2}; r.add<Sprite>(e, s);
    Camera2D cam; cam.pos = {20, 20}; cam.clear = {0, 0, 0, 255};
    Image f(40, 40);
    renderScene2D(r, f, cam);
    CHECK(f.get(20 - 1, 20).r == 255 && f.get(20 + 1, 20).b == 255 && f.get(5, 5).r == 0);
    r.get<Sprite>(e)->flipX = true; renderScene2D(r, f, cam);
    CHECK(f.get(20 - 1, 20).b == 255 && f.get(20 + 1, 20).r == 255);
    r.get<Sprite>(e)->flipX = false; r.get<Transform2D>(e)->rotation = kPi; renderScene2D(r, f, cam);   // поворот на 180°
    CHECK(f.get(20 - 1, 20).b == 255 && f.get(20 + 1, 20).r == 255);
    // слои: спрайт с большим layer рисуется поверх
    const Entity top = r.create(); r.add<Transform2D>(top, Vec2{20, 20});
    Sprite g; g.tex = std::make_shared<Image>(2, 2, Color{0, 255, 0, 255}); g.src = {0, 0, 2, 2}; g.pivot = {1, 1}; g.layer = 5; r.add<Sprite>(top, g);
    renderScene2D(r, f, cam);
    CHECK(f.get(20, 20).g == 255);
}
TEST(render2d_tilemap_and_camera_zoom) {
    Registry r;
    auto m = std::make_shared<TileMap>(); m->w = 2; m->h = 1; m->tileSize = 4; m->columns = 2; m->tiles = {0, 1};
    m->tileset = std::make_shared<Image>(8, 4, Color{255, 0, 0, 255});
    for (int y = 0; y < 4; ++y) for (int x = 4; x < 8; ++x) m->tileset->set(x, y, {0, 255, 0, 255});
    r.add<TileMapRef>(r.create(), m);
    Camera2D cam; cam.pos = {4, 2}; cam.zoom = 2;
    Image f(16, 8); renderScene2D(r, f, cam);
    CHECK(f.get(4, 4).r == 255 && f.get(12, 4).g == 255);       // левая плитка красная, правая зелёная; масштаб ×2
}

// ================================================================= 3D
TEST(mesh_generators_are_consistent) {
    for (auto m : {Mesh::cube(), Mesh::plane(), Mesh::sphere()}) {
        CHECK(m->pos.size() == m->normal.size() && m->pos.size() == m->uv.size() && !m->tris.empty());
        for (auto& t : m->tris) for (auto i : t) CHECK(i < m->pos.size());
        // нормали единичные, а грани смотрят в сторону своей нормали (правильная намотка)
        for (auto& t : m->tris) {
            const Vec3 n = (m->pos[t[1]] - m->pos[t[0]]).cross(m->pos[t[2]] - m->pos[t[0]]);
            if (n.length() < 1e-6f) continue;
            CHECK(n.dot(m->normal[t[0]]) > 0);
        }
    }
}
TEST(obj_parser) {
    std::string err;
    auto m = Mesh::parseObj("v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 1\nf 1/1/1 2/2/1 3/3/1 4/4/1\n", &err);
    CHECK(m && m->tris.size() == 2 && m->pos.size() == 4 && m->normal[0].z == 1.f);   // четырёхугольник → 2 треугольника
    auto n = Mesh::parseObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\n", &err);
    CHECK(n && n->tris.size() == 1 && n->normal[0].z > 0.9f);                          // отрицательные индексы + нормаль по грани
    CHECK(!Mesh::parseObj("v 0 0 0\nf 1 2 3\n", &err) && !err.empty());                // индексы вне диапазона
    CHECK(!Mesh::parseObj("# пусто\n", &err));
}
static Entity box3(Registry& r, Vec3 pos, Vec3 half, bool body) {
    const Entity e = r.create(); Transform3D t; t.pos = pos; r.add<Transform3D>(e, t); Box3D b; b.half = half; r.add<Box3D>(e, b); if (body) r.add<Body3D>(e); return e;
}
TEST(physics3d_lands_and_collides) {
    Registry r; PhysicsWorld3D ph;
    box3(r, {0, -0.5f, 0}, {20, 0.5f, 20}, false);               // пол, верх на y=0
    box3(r, {3, 1, 0}, {0.5f, 1, 5}, false);                      // стена
    const Entity e = box3(r, {0, 5, 0}, {0.5f, 0.5f, 0.5f}, true);
    for (int i = 0; i < 200; ++i) ph.step(r, 1.f / 60);
    NEAR(r.get<Transform3D>(e)->pos.y, 0.5f, 0.001);
    CHECK(r.get<Body3D>(e)->onGround);
    for (int i = 0; i < 100; ++i) { r.get<Body3D>(e)->vel.x = 10; ph.step(r, 1.f / 60); }
    NEAR(r.get<Transform3D>(e)->pos.x, 2.0f, 0.001);             // стена на x=2.5, ширина героя 0.5
    // высокая скорость падения не пробивает пол
    r.get<Transform3D>(e)->pos = {0, 3, 0}; r.get<Body3D>(e)->vel = {0, -200, 0};
    ph.step(r, 0.1f); CHECK(r.get<Transform3D>(e)->pos.y >= 0.499f);
}
TEST(raycast3d) {
    Registry r;
    const Entity a = box3(r, {0, 0, -5}, {1, 1, 1}, false), b = box3(r, {0, 0, -10}, {1, 1, 1}, false);
    float d = 0;
    CHECK(raycast3D(r, {0, 0, 0}, {0, 0, -1}, 100, &d) == a);
    NEAR(d, 4.0, 1e-4);
    CHECK(raycast3D(r, {0, 0, 0}, {0, 0, -1}, 3, &d) == kNullEntity);
    CHECK(raycast3D(r, {5, 0, 0}, {0, 0, -1}, 100, &d) == kNullEntity);
    (void)b;
}
TEST(render3d_cube_visible_depth_ordered_and_culled) {
    Registry r;
    auto addCube = [&](Vec3 p, Color c) { const Entity e = r.create(); Transform3D t; t.pos = p; r.add<Transform3D>(e, t); MeshRenderer m; m.mesh = Mesh::cube(2); m.color = c; r.add<MeshRenderer>(e, m); return e; };
    addCube({0, 0, 0}, {255, 0, 0, 255});
    Camera3D cam; cam.pos = {0, 0, 8}; cam.target = {0, 0, 0}; cam.clear = {10, 10, 10, 255};
    Image f(64, 64);
    renderScene3D(r, f, cam);
    const Color mid = f.get(32, 32), corner = f.get(1, 1);
    CHECK(mid.r > 100 && mid.g < 5 && mid.b < 5);                 // красный куб в центре
    CHECK(corner.r < 40 && corner.g < 40);                        // по углам — фон
    // куб поближе к камере закрывает дальний
    addCube({0, 0, 3}, {0, 255, 0, 255});
    renderScene3D(r, f, cam);
    CHECK(f.get(32, 32).g > 100 && f.get(32, 32).r < 5);
    // камера внутри/за кубом: отсечение по ближней плоскости не должно падать и давать мусор
    cam.pos = {0, 0, 3.5f};
    renderScene3D(r, f, cam);
    CHECK(f.w == 64);
    // камера смотрит в другую сторону — кадр пуст
    cam.pos = {0, 0, 8}; cam.target = {0, 0, 20};
    renderScene3D(r, f, cam);
    CHECK(f.get(32, 32).r < 40 && f.get(32, 32).g < 40);
}
TEST(render3d_lighting_darker_on_unlit_side) {
    Registry r;
    const Entity e = r.create(); r.add<Transform3D>(e); MeshRenderer m; m.mesh = Mesh::plane(10); m.color = {200, 200, 200, 255}; r.add<MeshRenderer>(e, m);
    Camera3D cam; cam.pos = {0, 5, 0.01f}; cam.target = {0, 0, 0}; cam.up = {0, 0, -1};
    cam.lightDir = {0, -1, 0};
    Image lit(32, 32); renderScene3D(r, lit, cam);
    cam.lightDir = {0, 1, 0};                                       // свет снизу — верх плоскости не освещён
    Image dark(32, 32); renderScene3D(r, dark, cam);
    CHECK(lit.get(16, 16).r > 190 && dark.get(16, 16).r < 70);
}
TEST(render3d_texture_sampling) {
    Registry r;
    auto tex = std::make_shared<Image>(2, 1); tex->set(0, 0, {255, 0, 0, 255}); tex->set(1, 0, {0, 0, 255, 255});
    const Entity e = r.create(); r.add<Transform3D>(e); MeshRenderer m; m.mesh = Mesh::plane(10); m.texture = tex; m.color = {255, 255, 255, 255}; r.add<MeshRenderer>(e, m);
    Camera3D cam; cam.pos = {0, 5, 0.01f}; cam.target = {0, 0, 0}; cam.up = {0, 0, -1}; cam.lightDir = {0, -1, 0};
    Image f(64, 64); renderScene3D(r, f, cam);
    int reds = 0, blues = 0;
    for (int x = 0; x < 64; ++x) { const Color c = f.get(x, 32); if (c.r > 150 && c.b < 60) ++reds; if (c.b > 150 && c.r < 60) ++blues; }
    CHECK(reds > 5 && blues > 5);
}

// ================================================================= звук
TEST(audio_tone_and_wav_roundtrip) {
    auto t = AudioClip::tone(440, 0.5f, AudioClip::Wave::Sine, 0.5f);
    CHECK(t->frames() == 22050);
    float mx = 0; for (float s : t->samples) mx = std::max(mx, std::abs(s));
    CHECK(mx > 0.45f && mx <= 0.5f + 1e-4f);
    std::string err;
    auto back = AudioClip::parseWav(t->toWav16(), &err);
    CHECK(back && back->frames() == t->frames() && back->channels == 1 && back->sampleRate == 44100);
    double e = 0; for (std::size_t i = 0; i < t->samples.size(); ++i) e = std::max(e, double(std::abs(t->samples[i] - back->samples[i])));
    CHECK(e < 1e-3);
    CHECK(!AudioClip::parseWav({1, 2, 3}, &err) && !err.empty());
    auto bad = t->toWav16(); bad[20] = 2;                          // формат ADPCM — не поддерживается
    CHECK(!AudioClip::parseWav(bad, &err));
}
TEST(audio_mixer_mix_pan_loop_and_stop) {
    auto c = std::make_shared<AudioClip>(); c->sampleRate = 1000; c->channels = 1; c->samples.assign(100, 0.5f);
    AudioMixer m(1000);
    std::vector<float> buf(2 * 50);
    m.play(c, 1.f, -1.f);                                          // полностью влево
    m.render(buf.data(), 50);
    NEAR(buf[0], 0.5, 1e-3); NEAR(buf[1], 0.0, 1e-3);
    m.play(c, 1.f, 0.f); m.play(c, 1.f, 0.f);
    m.render(buf.data(), 50);
    CHECK(buf[0] <= 1.f && buf[1] <= 1.f);                         // сумма ограничена, без перегруза за ±1
    CHECK(m.voices() == 2);                                        // первый (начатый раньше) клип уже доиграл
    m.render(buf.data(), 50);                                      // остальные по 100 кадров доиграли
    CHECK(m.voices() == 0);
    const auto h = m.play(c, 1.f, 0.f, true);
    for (int i = 0; i < 5; ++i) m.render(buf.data(), 50);
    CHECK(m.isPlaying(h));                                         // зацикленный звук живёт
    m.stop(h); CHECK(!m.isPlaying(h));
    // тишина после остановки
    m.render(buf.data(), 50); CHECK(buf[10] == 0.f);
}
TEST(audio_positional) {
    auto c = std::make_shared<AudioClip>(); c->sampleRate = 1000; c->samples.assign(100, 0.5f);
    AudioMixer m(1000);
    CHECK(m.playAt(c, {0, 0}, {100, 0}, 50) == 0);                 // слишком далеко — не играет
    CHECK(m.playAt(c, {0, 0}, {10, 0}, 50) != 0);
    std::vector<float> b1(2); m.render(b1.data(), 1);
    CHECK(b1[1] > b1[0]);                                          // источник справа — правый канал громче
    m.stopAll();
    m.playAt(c, {0, 0}, {40, 0}, 50); std::vector<float> far(2); m.render(far.data(), 1);
    m.stopAll(); m.playAt(c, {0, 0}, {5, 0}, 50); std::vector<float> near(2); m.render(near.data(), 1);
    CHECK(near[0] + near[1] > far[0] + far[1]);                    // ближе — громче
}

// ================================================================= рисование и шрифт
TEST(draw_fill_blit_and_clipping) {
    Image im(8, 8, Color{0, 0, 0, 255});
    fillRect(im, -5, -5, 10, 10, {255, 0, 0, 255});             // частично за границей — не падает
    CHECK(im.get(0, 0).r == 255 && im.get(4, 4).r == 255 && im.get(5, 5).r == 0);
    fillRect(im, 6, 6, 5, 5, {0, 255, 0, 128});                  // полупрозрачная заливка смешивается
    CHECK(im.get(7, 7).g > 100 && im.get(7, 7).g < 140);
    Image src(2, 2, Color{0, 0, 255, 255}); src.set(0, 0, {255, 255, 255, 255});
    Image dst(6, 6, Color{0, 0, 0, 255});
    blit(dst, src, {0, 0, 2, 2}, 1, 1, false, {255, 255, 255, 255}, 2);   // увеличение ×2
    CHECK(dst.get(1, 1).r == 255 && dst.get(2, 2).r == 255 && dst.get(3, 1).b == 255 && dst.get(5, 5).b == 0);
    Image fl(6, 6, Color{0, 0, 0, 255}); blit(fl, src, {0, 0, 2, 2}, 0, 0, true);
    CHECK(fl.get(1, 0).r == 255 && fl.get(0, 0).b == 255);       // отражение
    blit(dst, src, {0, 0, 99, 99}, -50, -50);                    // мусорные параметры безопасны
    Image tile(4, 1, Color{0, 0, 0, 255}); tile.set(0, 0, {255, 0, 0, 255});
    Image bg(10, 1); blitTiledX(bg, tile, 1, 0);
    CHECK(bg.get(3, 0).r == 255 && bg.get(7, 0).r == 255 && bg.get(0, 0).r == 0);   // повтор со сдвигом
}
TEST(utf8_and_text_wrap) {
    const std::string s = "Привіт, світе! \xD2\x91";
    CHECK(encodeUtf8(decodeUtf8(s)) == s);
    CHECK(decodeUtf8("\xFF").size() == 1 && decodeUtf8("\xD0").size() == 1);   // битый UTF-8 не роняет программу
    BitmapFont f;
    json::Value dummy;
    Image atlas(8 * 16, 8 * 4, Color{255, 255, 255, 255});
    CHECK(parseFont(R"({"cellW":8,"cellH":8,"columns":16,"chars":" abcdefghij?","advance":[3,6,6,6,6,6,6,6,6,6,6,6]})", atlas, f));
    CHECK(measureText(f, "abc") == 18 && measureText(f, "a b") == 15);
    const auto lines = wrapText(f, "aaa bbb ccc ddd", 24);                 // в 24 px влезает «aaa» (18) + пробел + «b…» не влезает
    CHECK(lines.size() == 4 && lines[0] == "aaa" && lines[3] == "ddd");
    CHECK(wrapText(f, "a\nb", 100).size() == 2);
    CHECK(wrapText(f, "", 100).size() == 1);
    CHECK(wrapText(f, "supercalifragilistic", 10).size() == 1);           // слишком длинное слово не зацикливает перенос
    BitmapFont bad; CHECK(!parseFont(R"({"cellW":8,"cellH":8,"columns":16,"chars":"abc"})", Image(4, 4), bad));
}
TEST(real_font_draws_cyrillic) {
    BitmapFont f; std::string err;
    CHECK(loadFont(std::string(NX_TEST_DATA) + "/../../../game/assets/font/font.json", f, &err));
    Image a(200, 20), b(200, 20);
    drawText(a, f, 2, 2, "Привіт", {255, 255, 255, 255});
    drawText(b, f, 2, 2, "??????", {255, 255, 255, 255});
    int pa = 0; for (std::size_t i = 3; i < a.px.size(); i += 4) pa += a.px[i] > 0;
    CHECK(pa > 40 && a.px != b.px);                                      // кириллица действительно нарисована, а не «?»
    CHECK(measureText(f, "Привіт") > 20);
}

// ================================================================= цикл приложения
TEST(app_headless_fixed_step) {
    AppConfig cfg; cfg.maxFrames = 10; cfg.fixedStep = 1.f / 60; cfg.width = 8; cfg.height = 8;
    int updates = 0, draws = 0; float total = 0;
    const int steps = runApp(cfg, [&](float dt, const Input&) { ++updates; total += dt; }, [&](Image& f) { ++draws; CHECK(f.w == 8); });
#ifdef _WIN32
    (void)steps;                                                   // в Windows открывается настоящее окно — время реальное
    CHECK(draws == 10);
#else
    CHECK(steps == 10 && updates == 10 && draws == 10);
    NEAR(total, 10.0 / 60, 1e-4);
#endif
}

int main() {
    for (auto& c : cases()) {
        g_cur = c.name;
        const int before = g_fail;
        c.fn();
        std::printf("%s %s\n", g_fail == before ? "PASS" : "FAIL", c.name);
    }
    std::printf("\nПроверок: %d, провалено: %d\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
