#include "nx/game2d.h"

#include <algorithm>
#include <cmath>

#include "nx/json.h"

namespace nx {

// ================================================================= спрайт-лист
int SpriteSheet::clipIndex(const std::string& name) const {
    for (std::size_t i = 0; i < clips.size(); ++i) if (clips[i].name == name) return int(i);
    return -1;
}

std::shared_ptr<SpriteSheet> parseSpriteSheet(const std::string& text, std::shared_ptr<Image> image, std::string* err) {
    json::Value v;
    if (!json::parse(text, v, err)) return nullptr;
    if (!v.isObject() || !v["frames"].isArray()) { if (err) *err = "В JSON нет списка frames"; return nullptr; }
    auto s = std::make_shared<SpriteSheet>();
    s->image = std::move(image);
    for (const auto& f : v["frames"].a) {
        SheetFrame fr;
        fr.rect = {f["x"].integer(), f["y"].integer(), f["w"].integer(), f["h"].integer()};
        fr.durationMs = std::max(1, f["durationMs"].integer(100));
        if (fr.rect.w <= 0 || fr.rect.h <= 0) { if (err) *err = "Кадр с нулевым размером"; return nullptr; }
        if (s->image && (fr.rect.x < 0 || fr.rect.y < 0 || fr.rect.x + fr.rect.w > s->image->w || fr.rect.y + fr.rect.h > s->image->h)) { if (err) *err = "Кадр выходит за пределы картинки"; return nullptr; }
        s->frames.push_back(fr);
    }
    for (const auto& c : v["clips"].a) {
        SheetClip cl{c["name"].str(), c["from"].integer(), c["to"].integer(), c["loop"].boolean(true)};
        if (cl.from < 0 || cl.to < cl.from || cl.to >= int(s->frames.size())) continue;   // битый клип пропускаем
        s->clips.push_back(cl);
    }
    if (s->clips.empty() && !s->frames.empty()) s->clips.push_back({"all", 0, int(s->frames.size()) - 1, true});
    s->pivot = {float(v["pivot"]["x"].num()), float(v["pivot"]["y"].num())};
    s->pixelsPerUnit = float(v["pixelsPerUnit"].num(100));
    return s;
}

static std::string dirOf(const std::string& p) { const auto i = p.find_last_of("/\\"); return i == std::string::npos ? std::string() : p.substr(0, i + 1); }

std::shared_ptr<SpriteSheet> loadSpriteSheet(const std::string& jsonPath, std::string* err) {
    bool ok = false;
    const auto d = readFile(jsonPath, &ok);
    if (!ok) { if (err) *err = "Не удалось открыть " + jsonPath; return nullptr; }
    const std::string text(d.begin(), d.end());
    json::Value v;
    if (!json::parse(text, v, err)) return nullptr;
    const std::string imgName = v["image"].str();
    if (imgName.empty() || imgName.find("..") != std::string::npos) { if (err) *err = "Неверное имя картинки в JSON"; return nullptr; }   // не выходим из папки
    auto img = std::make_shared<Image>();
    if (!loadPng(dirOf(jsonPath) + imgName, *img, err)) return nullptr;
    return parseSpriteSheet(text, img, err);
}

void Animator::play(const std::string& name, bool restart) {
    if (!sheet) return;
    const int i = sheet->clipIndex(name);
    if (i < 0) return;
    if (i != clip || restart) { clip = i; time = 0; finished = false; }
    playing = true;
}

void updateAnimators(Registry& r, float dt) {
    r.each<Animator, Sprite>([&](Entity, Animator& a, Sprite& sp) {
        if (!a.sheet || a.sheet->clips.empty()) return;
        a.clip = std::clamp(a.clip, 0, int(a.sheet->clips.size()) - 1);
        const SheetClip& c = a.sheet->clips[a.clip];
        if (a.playing && !a.finished) a.time += dt * a.speed;
        int total = 0;
        for (int i = c.from; i <= c.to; ++i) total += a.sheet->frames[i].durationMs;
        float ms = a.time * 1000.f;
        if (c.loop && total > 0) ms = std::fmod(ms, float(total));
        else if (ms >= float(total)) { ms = float(total) - 1; a.finished = true; }
        int idx = c.to;
        float acc = 0;
        for (int i = c.from; i <= c.to; ++i) { acc += float(a.sheet->frames[i].durationMs); if (ms < acc) { idx = i; break; } }
        sp.tex = a.sheet->image;
        sp.src = a.sheet->frames[idx].rect;
        sp.pivot = a.sheet->pivot;
    });
}

// ================================================================= карта плиток
bool TileMap::isSolid(int tx, int ty) const {
    const int id = at(tx, ty);
    return id >= 0 && std::find(solidIds.begin(), solidIds.end(), id) != solidIds.end();
}

std::shared_ptr<TileMap> parseTileMap(const std::string& text, std::shared_ptr<Image> tileset, std::string* err) {
    json::Value v;
    if (!json::parse(text, v, err)) return nullptr;
    auto m = std::make_shared<TileMap>();
    m->w = v["width"].integer(); m->h = v["height"].integer(); m->tileSize = v["tileSize"].integer(16);
    m->columns = std::max(1, v["columns"].integer(1));
    if (m->w <= 0 || m->h <= 0 || m->w > 4096 || m->h > 4096 || m->tileSize <= 0) { if (err) *err = "Неверный размер карты"; return nullptr; }
    if (v["tiles"].size() != std::size_t(m->w) * m->h) { if (err) *err = "Число плиток не равно width*height"; return nullptr; }
    for (const auto& t : v["tiles"].a) m->tiles.push_back(t.integer(-1));
    for (const auto& t : v["solid"].a) m->solidIds.push_back(t.integer());
    m->tileset = std::move(tileset);
    return m;
}

std::shared_ptr<TileMap> loadTileMap(const std::string& path, std::string* err) {
    bool ok = false;
    const auto d = readFile(path, &ok);
    if (!ok) { if (err) *err = "Не удалось открыть " + path; return nullptr; }
    const std::string text(d.begin(), d.end());
    json::Value v;
    if (!json::parse(text, v, err)) return nullptr;
    const std::string name = v["tileset"].str();
    if (name.empty() || name.find("..") != std::string::npos) { if (err) *err = "Неверное имя набора плиток"; return nullptr; }
    auto img = std::make_shared<Image>();
    if (!loadPng(dirOf(path) + name, *img, err)) return nullptr;
    return parseTileMap(text, img, err);
}

// ================================================================= физика
namespace {
struct Box { float x0, y0, x1, y1; };
Box boxOf(const Transform2D& t, const Collider2D& c) {
    const float cx = t.pos.x + c.offset.x, cy = t.pos.y + c.offset.y;
    return {cx - c.half.x, cy - c.half.y, cx + c.half.x, cy + c.half.y};
}
bool overlap(const Box& a, const Box& b) { return a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0; }
bool canCollide(const Collider2D& a, const Collider2D& b) { return (a.layer & b.mask) && (b.layer & a.mask); }

// Выталкивает бокс по одной оси из твёрдого прямоугольника; возвращает сдвиг (0 — нет пересечения).
float pushOut(const Box& me, const Box& wall, bool xAxis, float vel) {
    if (!overlap(me, wall)) return 0;
    if (xAxis) return vel > 0 ? wall.x0 - me.x1 : (vel < 0 ? wall.x1 - me.x0 : ((me.x0 + me.x1) < (wall.x0 + wall.x1) ? wall.x0 - me.x1 : wall.x1 - me.x0));
    return vel > 0 ? wall.y0 - me.y1 : (vel < 0 ? wall.y1 - me.y0 : ((me.y0 + me.y1) < (wall.y0 + wall.y1) ? wall.y0 - me.y1 : wall.y1 - me.y0));
}
}  // namespace

void PhysicsWorld2D::step(Registry& r, float dt) {
    contacts.clear();
    dt = std::clamp(dt, 0.f, 0.1f);   // защита от «прыжка» после паузы

    struct Solid { Entity e; Box b; Collider2D c; };
    std::vector<Solid> solids;        // статика: коллайдеры без тела или кинематические, не триггеры
    std::vector<TileMap*> maps;
    r.each<TileMapRef>([&](Entity, TileMapRef& m) { if (m.map) maps.push_back(m.map.get()); });
    r.each<Transform2D, Collider2D>([&](Entity e, Transform2D& t, Collider2D& c) {
        if (c.trigger) return;
        const Body2D* b = r.get<Body2D>(e);
        if (!b || b->kinematic) solids.push_back({e, boxOf(t, c), c});
    });

    r.each<Transform2D, Collider2D, Body2D>([&](Entity e, Transform2D& t, Collider2D& c, Body2D& b) {
        if (b.kinematic) { t.pos += b.vel * dt; return; }
        b.vel.y += gravity.y * b.gravityScale * dt;
        b.vel.x += gravity.x * b.gravityScale * dt;
        b.onGround = false;
        // дробим шаг, чтобы быстрое тело за один подшаг не пролетало дальше четверти своего размера (иначе пробьёт тонкую стену)
        const float lim = std::max(1.f, std::min(std::min(c.half.x, c.half.y) * 0.5f, 4.f));
        const int sub = std::clamp(int(std::ceil(std::max(std::abs(b.vel.x), std::abs(b.vel.y)) * dt / lim)), 1, 64);
        const float sdt = dt / float(sub);
        for (int si = 0; si < sub; ++si)
        for (int axis = 0; axis < 2; ++axis) {
            const bool xa = axis == 0;
            const float v = xa ? b.vel.x : b.vel.y;
            (xa ? t.pos.x : t.pos.y) += v * sdt;
            if (c.trigger) continue;
            // несколько проходов: после выталкивания из одной стены можно упереться в другую
            for (int pass = 0; pass < 4; ++pass) {
                const Box me = boxOf(t, c);
                float fix = 0;
                for (const Solid& s : solids)
                    if (s.e != e && canCollide(c, s.c)) { fix = pushOut(me, s.b, xa, v); if (fix != 0) break; }
                if (fix == 0)
                    for (TileMap* m : maps) {
                        const int ts = m->tileSize;
                        const int tx0 = int(std::floor((me.x0 - m->origin.x) / ts)), tx1 = int(std::floor((me.x1 - m->origin.x - 0.0001f) / ts));
                        const int ty0 = int(std::floor((me.y0 - m->origin.y) / ts)), ty1 = int(std::floor((me.y1 - m->origin.y - 0.0001f) / ts));
                        for (int ty = ty0; ty <= ty1 && fix == 0; ++ty)
                            for (int tx = tx0; tx <= tx1; ++tx)
                                if (m->isSolid(tx, ty)) {
                                    const Box wall{m->origin.x + tx * ts, m->origin.y + ty * ts, m->origin.x + (tx + 1) * ts, m->origin.y + (ty + 1) * ts};
                                    fix = pushOut(me, wall, xa, v);
                                    if (fix != 0) break;
                                }
                        if (fix != 0) break;
                    }
                if (fix == 0) break;
                (xa ? t.pos.x : t.pos.y) += fix;
                if (xa) b.vel.x = 0; else { if (fix < 0 && v > 0) b.onGround = true; b.vel.y = 0; }
            }
        }
    });

    // пересечения: триггеры и тела друг с другом
    std::vector<std::pair<Entity, Box>> boxes;
    std::vector<const Collider2D*> cols;
    r.each<Transform2D, Collider2D>([&](Entity e, Transform2D& t, Collider2D& c) { boxes.push_back({e, boxOf(t, c)}); cols.push_back(&c); });
    for (std::size_t i = 0; i < boxes.size(); ++i)
        for (std::size_t j = i + 1; j < boxes.size(); ++j) {
            if (!canCollide(*cols[i], *cols[j]) || !overlap(boxes[i].second, boxes[j].second)) continue;
            const bool trig = cols[i]->trigger || cols[j]->trigger;
            const bool bothStatic = !r.has<Body2D>(boxes[i].first) && !r.has<Body2D>(boxes[j].first);
            if (!bothStatic) contacts.push_back({boxes[i].first, boxes[j].first, trig});
        }
}

// ================================================================= отрисовка
namespace {
struct Item { int layer; Entity e; };
inline Color sample(const Image& im, const IRect& src, float u, float v, bool flip) {
    int x = int(std::floor(u)), y = int(std::floor(v));
    if (x < 0 || y < 0 || x >= src.w || y >= src.h) return {0, 0, 0, 0};
    if (flip) x = src.w - 1 - x;
    return im.get(src.x + x, src.y + y);
}
}  // namespace

void renderScene2D(Registry& r, Image& frame, const Camera2D& cam) {
    if (cam.clearFrame)
    for (std::size_t i = 0; i + 3 < frame.px.size(); i += 4) { frame.px[i] = cam.clear.r; frame.px[i + 1] = cam.clear.g; frame.px[i + 2] = cam.clear.b; frame.px[i + 3] = 255; }
    const float zoom = std::max(0.01f, cam.zoom);
    const float cx = frame.w * 0.5f, cy = frame.h * 0.5f;
    auto toScreen = [&](Vec2 w) { return Vec2{(w.x - cam.pos.x) * zoom + cx, (w.y - cam.pos.y) * zoom + cy}; };

    struct Drawable { int layer; bool isMap; Entity e; };
    std::vector<Drawable> list;
    r.each<TileMapRef>([&](Entity e, TileMapRef& m) { if (m.map) list.push_back({m.map->layer, true, e}); });
    r.each<Transform2D, Sprite>([&](Entity e, Transform2D&, Sprite& s) { if (s.visible && s.tex) list.push_back({s.layer, false, e}); });
    std::stable_sort(list.begin(), list.end(), [](const Drawable& a, const Drawable& b) { return a.layer < b.layer; });

    for (const Drawable& d : list) {
        if (d.isMap) {
            const TileMap& m = *r.get<TileMapRef>(d.e)->map;
            if (!m.tileset) continue;
            const int ts = m.tileSize;
            // рисуем только видимые плитки
            const int sx0 = 0, sy0 = 0;
            for (int ty = 0; ty < m.h; ++ty)
                for (int tx = 0; tx < m.w; ++tx) {
                    const int id = m.at(tx, ty);
                    if (id < 0) continue;
                    const Vec2 p0 = toScreen({m.origin.x + tx * ts, m.origin.y + ty * ts}), p1 = toScreen({m.origin.x + (tx + 1) * ts, m.origin.y + (ty + 1) * ts});
                    if (p1.x < sx0 || p1.y < sy0 || p0.x > frame.w || p0.y > frame.h) continue;
                    const int srcx = (id % m.columns) * ts, srcy = (id / m.columns) * ts;
                    for (int y = std::max(0, int(std::floor(p0.y))); y < std::min(frame.h, int(std::ceil(p1.y))); ++y)
                        for (int x = std::max(0, int(std::floor(p0.x))); x < std::min(frame.w, int(std::ceil(p1.x))); ++x) {
                            const int u = std::min(ts - 1, int((x + 0.5f - p0.x) / zoom)), v = std::min(ts - 1, int((y + 0.5f - p0.y) / zoom));
                            frame.blend(x, y, m.tileset->get(srcx + std::max(0, u), srcy + std::max(0, v)));
                        }
                }
            continue;
        }
        const Transform2D& t = *r.get<Transform2D>(d.e);
        const Sprite& s = *r.get<Sprite>(d.e);
        const float sxs = t.scale.x * zoom, sys = t.scale.y * zoom;
        if (std::abs(sxs) < 1e-6f || std::abs(sys) < 1e-6f || s.src.w <= 0 || s.src.h <= 0) continue;
        const Vec2 sp = toScreen(t.pos);
        const float cs = std::cos(t.rotation), sn = std::sin(t.rotation);
        // габариты спрайта на экране → ограничивающий прямоугольник
        const float ex = (std::abs(s.src.w) + std::abs(s.src.h)) * std::max(std::abs(sxs), std::abs(sys));
        const int x0 = std::max(0, int(sp.x - ex)), x1 = std::min(frame.w - 1, int(sp.x + ex));
        const int y0 = std::max(0, int(sp.y - ex)), y1 = std::min(frame.h - 1, int(sp.y + ex));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                // обратное преобразование: экран → локальные пиксели спрайта
                const float dx = x + 0.5f - sp.x, dy = y + 0.5f - sp.y;
                const float lx = (dx * cs + dy * sn) / sxs, ly = (-dx * sn + dy * cs) / sys;
                const float u = lx + (s.flipX ? s.src.w - s.pivot.x : s.pivot.x), v = ly + s.pivot.y;
                Color c = sample(*s.tex, s.src, u, v, s.flipX);
                if (c.a == 0) continue;
                c.r = std::uint8_t(c.r * s.tint.r / 255); c.g = std::uint8_t(c.g * s.tint.g / 255); c.b = std::uint8_t(c.b * s.tint.b / 255); c.a = std::uint8_t(c.a * s.tint.a / 255);
                frame.blend(x, y, c);
            }
    }
}

}  // namespace nx
