// Враги тумана: слизни (ходят), мыши (летают и пикируют), привидения (стреляют сгустками тумана).
#include "Game.h"

namespace game {

static float rnd() { static unsigned s = 987654321u; s = s * 1664525u + 1013904223u; return float((s >> 8) & 0xFFFF) / 65535.f; }

Entity Game::spawnEnemy(EnemyKind k, Vec2 pos) {
    const Entity e = world.create();
    world.add<Transform2D>(e, pos);
    Sprite sp; sp.layer = 8; world.add<Sprite>(e, sp);
    Animator& an = world.add<Animator>(e);
    Enemy& en = world.add<Enemy>(e);
    en.kind = k; en.home = pos; en.dir = rnd() < 0.5f ? -1.f : 1.f;
    Collider2D col;
    Body2D body;
    const char* sheet = "slime"; const char* clip = "move"; const char* key = "slime";
    switch (k) {
        case EnemyKind::Slime: col.half = {6, 4}; col.offset = {0, -4}; break;
        case EnemyKind::Bat: sheet = "bat"; clip = "fly"; key = "bat"; col.half = {6, 5}; col.trigger = true; body.kinematic = true; body.gravityScale = 0; break;
        case EnemyKind::Ghost: sheet = "ghost"; clip = "float"; key = "ghost"; col.half = {7, 9}; col.trigger = true; body.kinematic = true; body.gravityScale = 0; break;
    }
    const std::string base = std::string("enemies.") + key;
    en.hp = int(num(base + ".hp", k == EnemyKind::Slime ? 2 : (k == EnemyKind::Bat ? 1 : 2)));
    en.damage = int(num(base + ".damage", 1));
    an.sheet = assets.sheet(sheet);
    if (an.sheet) an.play(clip); else world.get<Sprite>(e)->visible = false;
    world.add<Body2D>(e, body);
    world.add<Collider2D>(e, col);
    en.timer = rnd() * 3.f;
    return e;
}

static void spawnPickup(Game& g, PickupKind kind, Vec2 pos) {
    const char* sheet = kind == PickupKind::Heart ? "heart" : "spark";
    const Entity e = g.world.create();
    g.world.add<Transform2D>(e, pos);
    Sprite sp; sp.layer = 5; g.world.add<Sprite>(e, sp);
    Animator& an = g.world.add<Animator>(e);
    an.sheet = g.assets.sheet(sheet);
    if (an.sheet) an.play("idle"); else g.world.get<Sprite>(e)->visible = false;
    g.world.add<Pickup>(e, Pickup{kind, 0});
    Collider2D col; col.half = {7, 7}; col.trigger = true;
    g.world.add<Collider2D>(e, col);
}

bool Game::damageEnemy(Entity e, int dmg, float knockDir) {
    Enemy* en = world.get<Enemy>(e);
    Transform2D* t = world.get<Transform2D>(e);
    if (!en || !t) return false;
    en->hp -= dmg;
    en->hurt = 0.25f;
    Body2D& b = *world.get<Body2D>(e);
    if (en->kind == EnemyKind::Slime) b.vel = {knockDir * 120.f, -100.f};
    fx.burst({t->pos.x, t->pos.y - 8}, 8, {170, 255, 190, 255}, 70, 0.4f, 200, 2);
    if (en->hp > 0) { play(sfx.hit); return false; }
    play(sfx.kill);
    fx.burst({t->pos.x, t->pos.y - 8}, 18, {120, 220, 150, 255}, 100, 0.7f, 150, 3);
    const Vec2 p = t->pos;
    Player* pl = world.get<Player>(hero);
    const float roll = rnd();
    if (roll < 0.15f && pl && pl->hp < pl->maxHp) spawnPickup(*this, PickupKind::Heart, {p.x, p.y - 8});
    else if (roll < 0.65f) spawnPickup(*this, PickupKind::Spark, {p.x, p.y - 8});
    world.destroy(e);
    return true;
}

void Game::spawnProjectile(Vec2 from, Vec2 vel) {
    const Entity e = world.create();
    world.add<Transform2D>(e, from);
    Sprite sp; sp.layer = 11; world.add<Sprite>(e, sp);
    Animator& an = world.add<Animator>(e);
    an.sheet = assets.sheet("bolt");
    if (an.sheet) an.play("idle"); else world.get<Sprite>(e)->visible = false;
    world.add<Projectile>(e, Projectile{vel, 1, 4.f});
}

void Game::updateEnemies(float dt) {
    if (hero == kNullEntity) return;
    const Vec2 hp = world.get<Transform2D>(hero)->pos;
    const Vec2 hc{hp.x, hp.y - 10};     // центр героя
    world.each<Enemy, Transform2D, Body2D, Sprite>([&](Entity e, Enemy& en, Transform2D& t, Body2D& b, Sprite& s) {
        en.hurt = std::max(0.f, en.hurt - dt);
        en.stun = std::max(0.f, en.stun - dt);
        s.tint = en.hurt > 0 ? Color{255, 120, 120, 255} : (en.stun > 0 ? Color{140, 190, 255, 255} : Color{255, 255, 255, 255});
        en.timer += dt;
        const bool kinematic = en.kind != EnemyKind::Slime;
        if (en.stun > 0) { if (kinematic) b.vel = {}; else b.vel.x = 0; return; }        // оглушён светом
        const std::string key = en.kind == EnemyKind::Slime ? "slime" : (en.kind == EnemyKind::Bat ? "bat" : "ghost");
        const float speed = num("enemies." + key + ".speed", en.kind == EnemyKind::Slime ? 28 : (en.kind == EnemyKind::Bat ? 105 : 40));

        switch (en.kind) {
            case EnemyKind::Slime: {
                if (en.hurt > 0) break;                                                   // в отлёте не управляем
                const bool noGroundAhead = b.onGround && !solidAtPixel(t.pos.x + en.dir * 10.f, t.pos.y + 2.f);
                const bool blocked = b.onGround && std::abs(t.pos.x - en.lastX) < 0.01f && en.timer > 0.3f;
                if (noGroundAhead || blocked) { en.dir = -en.dir; en.timer = 0; }
                en.lastX = t.pos.x;
                b.vel.x = en.dir * speed;
                s.flipX = en.dir > 0;
                break;
            }
            case EnemyKind::Bat: {
                const float dx = hc.x - t.pos.x, dy = hc.y - t.pos.y;
                en.aux -= dt;
                if (en.state == 0) {                      // висит и покачивается
                    const Vec2 goal{en.home.x + std::sin(en.timer * 2.f) * 22.f, en.home.y + std::cos(en.timer * 3.f) * 8.f};
                    b.vel = {(goal.x - t.pos.x) * 3.f, (goal.y - t.pos.y) * 3.f};
                    if (en.aux <= 0 && std::abs(dx) < 110.f && std::abs(dy) < 110.f) { en.state = 1; en.aux = 0.9f; en.target = hc; }
                } else if (en.state == 1) {               // пикирует на место, где был герой
                    const float d = std::max(1.f, std::hypot(en.target.x - t.pos.x, en.target.y - t.pos.y));
                    b.vel = {(en.target.x - t.pos.x) / d * speed, (en.target.y - t.pos.y) / d * speed};
                    if (en.aux <= 0 || d < 6.f) { en.state = 2; en.aux = 1.3f; }
                } else {                                  // возвращается домой
                    b.vel = {(en.home.x - t.pos.x) * 2.5f, (en.home.y - t.pos.y) * 2.5f};
                    if (en.aux <= 0 || std::hypot(en.home.x - t.pos.x, en.home.y - t.pos.y) < 6.f) { en.state = 0; en.aux = 1.f; }
                }
                if (std::abs(b.vel.x) > 4.f) s.flipX = b.vel.x > 0;
                break;
            }
            case EnemyKind::Ghost: {
                const float dx = hc.x - t.pos.x, dist = std::hypot(dx, hc.y - t.pos.y);
                if (dist < 230.f) {
                    const float want = dist > 110.f ? 1.f : (dist < 75.f ? -1.f : 0.f);
                    b.vel.x = sign(dx) * speed * want;
                    b.vel.y = (hc.y - 36.f - t.pos.y) * 1.4f + std::sin(en.timer * 3.f) * 10.f;
                    s.flipX = dx > 0;
                    if (en.timer > num("enemies.ghost.shootInterval", 2.4) && dist < 210.f) {
                        en.timer = 0;
                        const float d = std::max(1.f, dist);
                        const float bs = num("enemies.ghost.boltSpeed", 85);
                        spawnProjectile({t.pos.x, t.pos.y - 4}, {dx / d * bs, (hc.y - t.pos.y) / d * bs});
                    }
                } else b.vel = {(en.home.x - t.pos.x) * 0.8f, (en.home.y - t.pos.y) * 0.8f + std::sin(en.timer * 2.f) * 8.f};
                break;
            }
        }
    });
}

void Game::updateProjectiles(float dt) {
    if (hero == kNullEntity) return;
    const Vec2 hp = world.get<Transform2D>(hero)->pos;
    world.each<Projectile, Transform2D>([&](Entity e, Projectile& pr, Transform2D& t) {
        t.pos += pr.vel * dt;
        pr.life -= dt;
        if (pr.life <= 0 || solidAtPixel(t.pos.x, t.pos.y)) { fx.burst(t.pos, 5, {200, 160, 255, 255}, 30, 0.3f, 0, 2); world.destroy(e); return; }
        if (std::abs(t.pos.x - hp.x) < 8.f && std::abs(t.pos.y - (hp.y - 10.f)) < 12.f) { hurtHero(pr.damage, t.pos); world.destroy(e); }
    });
}

}  // namespace game
