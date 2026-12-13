#include "nx/game3d.h"

#include <algorithm>
#include <cmath>
#include <sstream>

#include "nx/image.h"

namespace nx {

// ================================================================= меши
std::shared_ptr<Mesh> Mesh::cube(float s) {
    auto m = std::make_shared<Mesh>();
    const float h = s * 0.5f;
    struct F { Vec3 n, u, v; };
    const F faces[6] = {{{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}, {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}, {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},
                        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}}, {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}};
    for (const F& f : faces) {
        const auto base = std::uint32_t(m->pos.size());
        const Vec3 c = f.n * h;
        m->pos.push_back(c - f.u * h - f.v * h); m->pos.push_back(c + f.u * h - f.v * h);
        m->pos.push_back(c + f.u * h + f.v * h); m->pos.push_back(c - f.u * h + f.v * h);
        for (int i = 0; i < 4; ++i) m->normal.push_back(f.n);
        m->uv.insert(m->uv.end(), {{0, 1}, {1, 1}, {1, 0}, {0, 0}});
        m->tris.push_back({base, base + 1, base + 2}); m->tris.push_back({base, base + 2, base + 3});
    }
    return m;
}
std::shared_ptr<Mesh> Mesh::plane(float s, int tiles) {
    auto m = std::make_shared<Mesh>();
    const float h = s * 0.5f;
    m->pos = {{-h, 0, h}, {h, 0, h}, {h, 0, -h}, {-h, 0, -h}};
    m->normal.assign(4, {0, 1, 0});
    const float t = float(std::max(1, tiles));
    m->uv = {{0, t}, {t, t}, {t, 0}, {0, 0}};
    m->tris = {{0, 1, 2}, {0, 2, 3}};
    return m;
}
std::shared_ptr<Mesh> Mesh::sphere(float rad, int rings, int segs) {
    auto m = std::make_shared<Mesh>();
    rings = std::max(3, rings); segs = std::max(3, segs);
    for (int i = 0; i <= rings; ++i) {
        const float a = kPi * i / rings;
        for (int j = 0; j <= segs; ++j) {
            const float b = 2 * kPi * j / segs;
            const Vec3 n{std::sin(a) * std::cos(b), std::cos(a), std::sin(a) * std::sin(b)};
            m->pos.push_back(n * rad); m->normal.push_back(n); m->uv.push_back({float(j) / segs, float(i) / rings});
        }
    }
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < segs; ++j) {
            const auto a = std::uint32_t(i * (segs + 1) + j), b = a + std::uint32_t(segs + 1);
            m->tris.push_back({a, a + 1, b}); m->tris.push_back({a + 1, b + 1, b});
        }
    return m;
}

std::shared_ptr<Mesh> Mesh::parseObj(const std::string& text, std::string* err) {
    std::vector<Vec3> v, vn; std::vector<Vec2> vt;
    auto m = std::make_shared<Mesh>();
    std::istringstream in(text);
    std::string line;
    int ln = 0;
    while (std::getline(in, line)) {
        ++ln;
        std::istringstream ls(line);
        std::string tag; ls >> tag;
        if (tag == "v") { Vec3 p; ls >> p.x >> p.y >> p.z; v.push_back(p); }
        else if (tag == "vn") { Vec3 p; ls >> p.x >> p.y >> p.z; vn.push_back(p); }
        else if (tag == "vt") { Vec2 p; ls >> p.x >> p.y; vt.push_back({p.x, 1.f - p.y}); }
        else if (tag == "f") {
            std::vector<std::uint32_t> idx;
            std::string tok;
            while (ls >> tok) {
                int a = 0, b = 0, c = 0;
                // v, v/vt, v//vn, v/vt/vn
                std::size_t p1 = tok.find('/'), p2 = p1 == std::string::npos ? p1 : tok.find('/', p1 + 1);
                try {
                    a = std::stoi(tok.substr(0, p1));
                    if (p1 != std::string::npos && p2 != p1 + 1) b = std::stoi(tok.substr(p1 + 1, p2 == std::string::npos ? std::string::npos : p2 - p1 - 1));
                    if (p2 != std::string::npos && p2 + 1 < tok.size()) c = std::stoi(tok.substr(p2 + 1));
                } catch (...) { if (err) *err = "Неверная грань в строке " + std::to_string(ln); return nullptr; }
                auto fix = [](int i, std::size_t n) { return i > 0 ? i - 1 : int(n) + i; };
                const int vi = fix(a, v.size());
                if (vi < 0 || vi >= int(v.size())) { if (err) *err = "Индекс вершины вне диапазона (строка " + std::to_string(ln) + ")"; return nullptr; }
                m->pos.push_back(v[vi]);
                const int ti = b ? fix(b, vt.size()) : -1, ni = c ? fix(c, vn.size()) : -1;
                m->uv.push_back(ti >= 0 && ti < int(vt.size()) ? vt[ti] : Vec2{});
                m->normal.push_back(ni >= 0 && ni < int(vn.size()) ? vn[ni] : Vec3{});
                idx.push_back(std::uint32_t(m->pos.size() - 1));
            }
            if (idx.size() < 3) { if (err) *err = "Грань меньше 3 вершин (строка " + std::to_string(ln) + ")"; return nullptr; }
            for (std::size_t k = 1; k + 1 < idx.size(); ++k) m->tris.push_back({idx[0], idx[k], idx[k + 1]});
        }
    }
    if (m->tris.empty()) { if (err) *err = "В OBJ нет граней"; return nullptr; }
    // нормали, которых не было в файле, считаем по граням
    for (const auto& t : m->tris) {
        if (m->normal[t[0]].length() > 0.f) continue;
        const Vec3 n = (m->pos[t[1]] - m->pos[t[0]]).cross(m->pos[t[2]] - m->pos[t[0]]).normalized();
        for (int k = 0; k < 3; ++k) m->normal[t[k]] = n;
    }
    return m;
}
std::shared_ptr<Mesh> Mesh::loadObj(const std::string& path, std::string* err) {
    bool ok = false;
    const auto d = readFile(path, &ok);
    if (!ok) { if (err) *err = "Не удалось открыть " + path; return nullptr; }
    return parseObj(std::string(d.begin(), d.end()), err);
}

// ================================================================= физика 3D (AABB)
namespace {
struct B3 { Vec3 lo, hi; };
B3 boxOf(const Transform3D& t, const Box3D& b) {
    const Vec3 c = t.pos + b.offset;
    const Vec3 h{b.half.x * std::abs(t.scale.x), b.half.y * std::abs(t.scale.y), b.half.z * std::abs(t.scale.z)};
    return {c - h, c + h};
}
bool ov(const B3& a, const B3& b) { return a.lo.x < b.hi.x && a.hi.x > b.lo.x && a.lo.y < b.hi.y && a.hi.y > b.lo.y && a.lo.z < b.hi.z && a.hi.z > b.lo.z; }
float comp(const Vec3& v, int a) { return a == 0 ? v.x : a == 1 ? v.y : v.z; }
void addc(Vec3& v, int a, float d) { if (a == 0) v.x += d; else if (a == 1) v.y += d; else v.z += d; }
}  // namespace

void PhysicsWorld3D::step(Registry& r, float dt) {
    contacts.clear();
    dt = std::clamp(dt, 0.f, 0.1f);
    struct S { Entity e; B3 b; };
    std::vector<S> solids;
    r.each<Transform3D, Box3D>([&](Entity e, Transform3D& t, Box3D& b) {
        if (b.trigger) return;
        const Body3D* body = r.get<Body3D>(e);
        if (!body || body->kinematic) solids.push_back({e, boxOf(t, b)});
    });
    r.each<Transform3D, Box3D, Body3D>([&](Entity e, Transform3D& t, Box3D& b, Body3D& body) {
        if (body.kinematic) { t.pos += body.vel * dt; return; }
        body.vel += gravity * (body.gravityScale * dt);
        body.onGround = false;
        const float lim = std::max(0.05f, std::min({b.half.x, b.half.y, b.half.z}) * 0.5f);
        const float speed = std::max({std::abs(body.vel.x), std::abs(body.vel.y), std::abs(body.vel.z)});
        const int sub = std::clamp(int(std::ceil(speed * dt / lim)), 1, 64);   // против «пролёта» сквозь тонкие стены
        const float sdt = dt / float(sub);
        for (int si = 0; si < sub; ++si)
        for (int axis : {0, 2, 1}) {   // Y последним — «стоит на земле» определяется надёжно
            const float v = comp(body.vel, axis);
            addc(t.pos, axis, v * sdt);
            if (b.trigger) continue;
            for (int pass = 0; pass < 4; ++pass) {
                const B3 me = boxOf(t, b);
                float fix = 0;
                for (const S& s : solids) {
                    if (s.e == e || !ov(me, s.b)) continue;
                    const float lo = comp(me.lo, axis), hi = comp(me.hi, axis), slo = comp(s.b.lo, axis), shi = comp(s.b.hi, axis);
                    fix = v > 0 ? slo - hi : (v < 0 ? shi - lo : ((lo + hi) < (slo + shi) ? slo - hi : shi - lo));
                    if (fix != 0) break;
                }
                if (fix == 0) break;
                addc(t.pos, axis, fix);
                if (axis == 1 && fix > 0 && v < 0) body.onGround = true;   // упёрлись снизу — стоим
                if (axis == 0) body.vel.x = 0; else if (axis == 1) body.vel.y = 0; else body.vel.z = 0;
            }
        }
    });
    std::vector<std::pair<Entity, B3>> all; std::vector<bool> trig;
    r.each<Transform3D, Box3D>([&](Entity e, Transform3D& t, Box3D& b) { all.push_back({e, boxOf(t, b)}); trig.push_back(b.trigger); });
    for (std::size_t i = 0; i < all.size(); ++i)
        for (std::size_t j = i + 1; j < all.size(); ++j)
            if (ov(all[i].second, all[j].second) && (r.has<Body3D>(all[i].first) || r.has<Body3D>(all[j].first)))
                contacts.push_back({all[i].first, all[j].first, bool(trig[i] || trig[j])});
}

Entity raycast3D(Registry& r, Vec3 o, Vec3 dir, float maxDist, float* dist) {
    dir = dir.normalized();
    Entity best = kNullEntity; float bestT = maxDist;
    r.each<Transform3D, Box3D>([&](Entity e, Transform3D& t, Box3D& b) {
        const B3 bx = boxOf(t, b);
        float t0 = 0, t1 = bestT;
        for (int a = 0; a < 3; ++a) {
            const float d = comp(dir, a), s = comp(o, a), lo = comp(bx.lo, a), hi = comp(bx.hi, a);
            if (std::abs(d) < 1e-9f) { if (s < lo || s > hi) return; continue; }
            float ta = (lo - s) / d, tb = (hi - s) / d;
            if (ta > tb) std::swap(ta, tb);
            t0 = std::max(t0, ta); t1 = std::min(t1, tb);
            if (t0 > t1) return;
        }
        if (t0 < bestT) { bestT = t0; best = e; }
    });
    if (best != kNullEntity && dist) *dist = bestT;
    return best;
}

// ================================================================= растеризатор
namespace {
struct CV { Vec4 p; Vec3 n; Vec2 uv; };
CV lerpCV(const CV& a, const CV& b, float t) {
    return {{a.p.x + (b.p.x - a.p.x) * t, a.p.y + (b.p.y - a.p.y) * t, a.p.z + (b.p.z - a.p.z) * t, a.p.w + (b.p.w - a.p.w) * t},
            a.n + (b.n - a.n) * t, {a.uv.x + (b.uv.x - a.uv.x) * t, a.uv.y + (b.uv.y - a.uv.y) * t}};
}
}  // namespace

void renderScene3D(Registry& r, Image& frame, const Camera3D& cam) {
    const int W = frame.w, H = frame.h;
    if (W <= 0 || H <= 0) return;
    // фон: лёгкий вертикальный градиент
    for (int y = 0; y < H; ++y) {
        const float k = float(y) / std::max(1, H - 1);
        for (int x = 0; x < W; ++x)
            frame.set(x, y, {std::uint8_t(cam.clear.r * (1.2f - 0.4f * k)), std::uint8_t(cam.clear.g * (1.2f - 0.4f * k)), std::uint8_t(cam.clear.b * (1.2f - 0.4f * k)), 255});
    }
    std::vector<float> zbuf(std::size_t(W) * H, 1e30f);
    const Mat4 view = Mat4::lookAt(cam.pos, cam.target, cam.up);
    const Mat4 proj = Mat4::perspective(cam.fovY, float(W) / H, cam.zNear, cam.zFar);
    const Mat4 vp = proj * view;
    const Vec3 L = (cam.lightDir * -1.f).normalized();

    r.each<Transform3D, MeshRenderer>([&](Entity, Transform3D& t, MeshRenderer& mr) {
        if (!mr.visible || !mr.mesh) return;
        const Mesh& mesh = *mr.mesh;
        const Mat4 model = t.matrix(), mvp = vp * model;
        std::vector<CV> verts(mesh.pos.size());
        for (std::size_t i = 0; i < verts.size(); ++i) {
            const Vec3& p = mesh.pos[i];
            verts[i].p = mvp * Vec4{p.x, p.y, p.z, 1};
            verts[i].n = i < mesh.normal.size() ? model.transformDir(mesh.normal[i]).normalized() : Vec3{0, 1, 0};
            verts[i].uv = i < mesh.uv.size() ? mesh.uv[i] : Vec2{};
        }
        for (const auto& tri : mesh.tris) {
            if (tri[0] >= verts.size() || tri[1] >= verts.size() || tri[2] >= verts.size()) continue;
            // отсечение по ближней плоскости (z >= -w)
            CV in[3] = {verts[tri[0]], verts[tri[1]], verts[tri[2]]};
            CV poly[4]; int n = 0;
            for (int i = 0; i < 3; ++i) {
                const CV &a = in[i], &b = in[(i + 1) % 3];
                const float da = a.p.z + a.p.w, db = b.p.z + b.p.w;
                if (da >= 0) poly[n++] = a;
                if ((da >= 0) != (db >= 0)) poly[n++] = lerpCV(a, b, da / (da - db));
            }
            if (n < 3) continue;
            for (int k = 1; k + 1 < n; ++k) {
                const CV* c[3] = {&poly[0], &poly[k], &poly[k + 1]};
                float sx[3], sy[3], sz[3], iw[3];
                bool bad = false;
                for (int i = 0; i < 3; ++i) {
                    if (c[i]->p.w <= 1e-6f) { bad = true; break; }
                    iw[i] = 1.f / c[i]->p.w;
                    sx[i] = (c[i]->p.x * iw[i] * 0.5f + 0.5f) * W;
                    sy[i] = (1.f - (c[i]->p.y * iw[i] * 0.5f + 0.5f)) * H;
                    sz[i] = c[i]->p.z * iw[i];
                }
                if (bad) continue;
                const float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
                if (area >= 0) continue;   // задняя грань (экранные Y вниз → лицевая имеет отрицательную площадь)
                const int x0 = std::max(0, int(std::floor(std::min({sx[0], sx[1], sx[2]})))), x1 = std::min(W - 1, int(std::ceil(std::max({sx[0], sx[1], sx[2]}))));
                const int y0 = std::max(0, int(std::floor(std::min({sy[0], sy[1], sy[2]})))), y1 = std::min(H - 1, int(std::ceil(std::max({sy[0], sy[1], sy[2]}))));
                for (int y = y0; y <= y1; ++y)
                    for (int x = x0; x <= x1; ++x) {
                        const float px = x + 0.5f, py = y + 0.5f;
                        float w0 = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) / area;
                        float w1 = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) / area;
                        const float w2 = 1.f - w0 - w1;
                        if (w0 < 0 || w1 < 0 || w2 < 0) continue;
                        const float z = w0 * sz[0] + w1 * sz[1] + w2 * sz[2];
                        float& zb = zbuf[std::size_t(y) * W + x];
                        if (z >= zb || z < -1.f || z > 1.f) continue;
                        // перспективно-корректные атрибуты
                        const float a0 = w0 * iw[0], a1 = w1 * iw[1], a2 = w2 * iw[2], inv = 1.f / (a0 + a1 + a2);
                        const Vec3 nrm = ((c[0]->n * a0 + c[1]->n * a1 + c[2]->n * a2) * inv).normalized();
                        const float lam = std::max(0.f, nrm.dot(L));
                        const float light = std::min(1.f, cam.ambient + (1.f - cam.ambient) * lam);
                        Color col = mr.color;
                        if (mr.texture && !mr.texture->empty()) {
                            const float u = (c[0]->uv.x * a0 + c[1]->uv.x * a1 + c[2]->uv.x * a2) * inv, v = (c[0]->uv.y * a0 + c[1]->uv.y * a1 + c[2]->uv.y * a2) * inv;
                            const float fu = u - std::floor(u), fv = v - std::floor(v);
                            const Color tc = mr.texture->get(std::min(mr.texture->w - 1, int(fu * mr.texture->w)), std::min(mr.texture->h - 1, int(fv * mr.texture->h)));
                            col = {std::uint8_t(tc.r * col.r / 255), std::uint8_t(tc.g * col.g / 255), std::uint8_t(tc.b * col.b / 255), tc.a};
                            if (tc.a < 128) continue;
                        }
                        zb = z;
                        frame.set(x, y, {std::uint8_t(col.r * light), std::uint8_t(col.g * light), std::uint8_t(col.b * light), 255});
                    }
            }
        }
    });
}

}  // namespace nx
