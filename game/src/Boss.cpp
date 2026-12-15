// Боссы. Три разных характера, но одна общая схема:
//   spawnBoss  — создаёт босса;  updateBoss — его «мозг» (по состоянию и фазе);  damageBoss — получение урона.
// Числа (здоровье, скорости, паузы) можно смело менять прямо здесь — это учебный код.
#include "Game.h"

namespace game {

static const char* kindName(BossKind k) { return k == BossKind::Miller ? "miller" : (k == BossKind::Queen ? "queen" : "keeper"); }

Entity Game::spawnBoss(BossKind k, Vec2 feet) {
    const Entity e = world.create();
    world.add<Transform2D>(e, feet);
    Sprite sp; sp.layer = 9; world.add<Sprite>(e, sp);
    Animator& an = world.add<Animator>(e);
    an.sheet = assets.sheet(std::string("boss_") + kindName(k));
    if (an.sheet) an.play("idle"); else world.get<Sprite>(e)->visible = false;
    Body2D body;
    Collider2D col; col.trigger = true;
    Boss b; b.kind = k; b.home = feet;
    const std::string key = std::string("bosses.") + kindName(k);
    if (k == BossKind::Miller) { b.maxHp = int(num(key + ".hp", 20)); col.half = {16, 24}; col.offset = {0, -24}; }
    else if (k == BossKind::Queen) { b.maxHp = int(num(key + ".hp", 18)); body.kinematic = true; body.gravityScale = 0; col.half = {14, 24}; col.offset = {0, -28}; b.home = {feet.x, feet.y - 36}; world.get<Transform2D>(e)->pos = b.home; }
    else { b.maxHp = int(num(key + ".hp", 26)); body.kinematic = true; body.gravityScale = 0; col.half = {14, 24}; col.offset = {0, -28}; b.home = {feet.x, feet.y - 36}; world.get<Transform2D>(e)->pos = b.home; }
    b.hp = b.maxHp;
    world.add<Body2D>(e, body);
    world.add<Collider2D>(e, col);
    world.add<Boss>(e, b);
    return e;
}

bool Game::damageBoss(Entity e, int dmg) {
    Boss* b = world.get<Boss>(e);
    Transform2D* t = world.get<Transform2D>(e);
    if (!b || !t || !b->active || b->hp <= 0 || b->hurt > 0) return false;
    b->hp -= dmg;
    b->hurt = 0.25f;
    fx.burst({t->pos.x, t->pos.y - 28}, 10, {255, 255, 255, 255}, 90, 0.4f, 100, 2);
    fx.shake(3);
    play(sfx.hit);
    if (b->hp > 0) return false;

    // ---- победа
    play(sfx.boom); fx.shake(10);
    fx.burst({t->pos.x, t->pos.y - 28}, 60, {255, 240, 190, 255}, 160, 1.2f, 80, 3);
    world.each<Projectile>([&](Entity p, Projectile&) { world.destroy(p); });
    world.each<Enemy>([&](Entity en, Enemy&) { world.destroy(en); });                    // призванные помощники исчезают
    const Vec2 where = t->pos;
    const BossKind kind = b->kind;
    world.destroy(e);
    boss_ = kNullEntity;
    world.each<ExitDoor>([&](Entity d, ExitDoor& ed) { ed.open = true; if (Animator* a = world.get<Animator>(d)) a->play("open"); });
    if (kind != BossKind::Keeper) {                    // осколок света падает из побеждённого босса
        const Entity s = world.create();
        world.add<Transform2D>(s, Vec2{where.x, where.y - 16});
        Sprite sp; sp.layer = 5; world.add<Sprite>(s, sp);
        Animator& an = world.add<Animator>(s); an.sheet = assets.sheet("shard"); if (an.sheet) an.play("idle");
        world.add<Pickup>(s, Pickup{PickupKind::Shard, 0});
        Collider2D col; col.half = {10, 12}; col.trigger = true; world.add<Collider2D>(s, col);
        const std::string id = std::string("boss_") + kindName(kind) + "_end";
        if (dialogue.has(id) && dialogue.start(id)) state = State::Dialogue;
    } else {
        pendingLevelDone = false;
        if (dialogue.has("boss_keeper_end") && dialogue.start("boss_keeper_end")) state = State::Dialogue;
    }
    return true;
}

static void fan(Game& g, Vec2 from, Vec2 target, int n, float spread, float speed) {
    const float base = std::atan2(target.y - from.y, target.x - from.x);
    for (int i = 0; i < n; ++i) {
        const float a = base + (i - (n - 1) * 0.5f) * spread;
        g.spawnProjectile(from, {std::cos(a) * speed, std::sin(a) * speed});
    }
}
static void ring(Game& g, Vec2 from, int n, float speed, float offset) {
    for (int i = 0; i < n; ++i) { const float a = offset + i * 6.2831853f / n; g.spawnProjectile(from, {std::cos(a) * speed, std::sin(a) * speed}); }
}

void Game::updateBoss(float dt) {
    if (hero == kNullEntity) return;
    const Vec2 hp = world.get<Transform2D>(hero)->pos;
    const Vec2 hc{hp.x, hp.y - 10};
    int aliveHelpers = 0;
    world.each<Enemy>([&](Entity, Enemy&) { ++aliveHelpers; });

    world.each<Boss, Transform2D, Body2D, Sprite>([&](Entity e, Boss& b, Transform2D& t, Body2D& body, Sprite& s) {
        if (b.hp <= 0) return;
        if (!b.active) {
            if (std::abs(hp.x - b.home.x) < 190.f && std::abs(hp.y - b.home.y) < 140.f) {
                b.active = true; b.timer = 1.5f;
                playMusic("boss");
                const std::string id = std::string("boss_") + kindName(b.kind) + "_start";
                if (dialogue.has(id) && dialogue.start(id)) state = State::Dialogue;
            }
            return;
        }
        b.hurt = std::max(0.f, b.hurt - dt);
        b.stun = std::max(0.f, b.stun - dt);
        s.tint = b.hurt > 0 ? Color{255, 120, 120, 255} : (b.stun > 0 ? Color{140, 190, 255, 255} : Color{255, 255, 255, 255});
        const float hpFrac = float(b.hp) / float(b.maxHp);
        b.phase = hpFrac > 0.5f ? 0 : (hpFrac > 0.25f ? 1 : 2);
        s.flipX = hp.x > t.pos.x;
        // касание босса ранит героя
        const Collider2D& col = *world.get<Collider2D>(e);
        if (b.stun <= 0 && std::abs(hc.x - (t.pos.x + col.offset.x)) < col.half.x + 5 && std::abs(hc.y - (t.pos.y + col.offset.y)) < col.half.y + 10) hurtHero(1, t.pos);
        if (b.stun > 0) { if (b.kind == BossKind::Miller) body.vel.x = 0; else body.vel = {}; return; }
        b.timer -= dt;

        switch (b.kind) {
            case BossKind::Miller: {
                // 0: идёт к герою   1: прыжок   2: ждёт приземления
                const float speed = b.phase == 0 ? 38.f : 55.f;
                if (b.state == 0) {
                    body.vel.x = sign(hp.x - t.pos.x) * speed;
                    if (b.timer <= 0) { b.state = 1; body.vel = {sign(hp.x - t.pos.x) * 90.f, -300.f}; b.timer = 0.3f; play(sfx.jump); }
                } else if (b.state == 1 && b.timer <= 0 && body.onGround) {       // приземлился: ударная волна в обе стороны
                    b.state = 0; b.timer = b.phase == 0 ? 2.4f : 1.6f; body.vel.x = 0;
                    fx.shake(6); play(sfx.boom);
                    spawnProjectile({t.pos.x - 14, t.pos.y - 5}, {-110.f, 0}); spawnProjectile({t.pos.x + 14, t.pos.y - 5}, {110.f, 0});
                    if (b.phase >= 1) fan(*this, {t.pos.x, t.pos.y - 40}, hc, 3, 0.35f, 90.f);
                }
                t.pos.x = std::clamp(t.pos.x, b.home.x - 150.f, b.home.x + 150.f);
                break;
            }
            case BossKind::Queen: {
                // состояния: 0 парит, 1 исчезает/перемещается
                body.vel = {(b.home.x - t.pos.x) * 0.0f, 0};
                if (b.timer <= 0) {
                    const float spots[3] = {-95.f, 0.f, 95.f};
                    const int pick = int(time * 7.3f) % 3;
                    fx.burst({t.pos.x, t.pos.y - 28}, 14, {230, 200, 255, 255}, 70, 0.5f, 0, 2);
                    t.pos = {b.home.x + spots[pick], b.home.y - (pick == 1 ? 20.f : 0.f)};
                    fx.burst({t.pos.x, t.pos.y - 28}, 14, {230, 200, 255, 255}, 70, 0.5f, 0, 2);
                    fan(*this, {t.pos.x, t.pos.y - 28}, hc, b.phase == 0 ? 3 : 5, 0.28f, 80.f);
                    play(sfx.flash, 0.5f);
                    if (b.phase >= 1 && aliveHelpers < 2) {                                         // отражения-слуги
                        spawnEnemy(EnemyKind::Ghost, {b.home.x - 110.f, b.home.y - 10.f});
                        spawnEnemy(EnemyKind::Ghost, {b.home.x + 110.f, b.home.y - 10.f});
                    }
                    b.timer = b.phase == 2 ? 1.5f : 2.3f;
                }
                t.pos.y += std::sin(time * 3.f) * 0.2f;
                break;
            }
            case BossKind::Keeper: {
                // Ґаврило: кольца света-тумана, рывки, призыв кажанів
                const float dashSpeed = b.phase == 2 ? 170.f : 130.f;
                if (b.state == 0) {                               // парит и стреляет кольцами
                    const Vec2 goal{b.home.x + std::sin(time * 0.9f) * 110.f, b.home.y - 10.f + std::sin(time * 1.7f) * 10.f};
                    body.vel = {(goal.x - t.pos.x) * 2.f, (goal.y - t.pos.y) * 2.f};
                    if (b.timer <= 0) {
                        b.aux_ = !b.aux_;
                        ring(*this, {t.pos.x, t.pos.y - 28}, b.phase == 2 ? 12 : 8, 70.f, b.aux_ ? 0.f : 0.4f);
                        play(sfx.flash, 0.5f);
                        b.count++;
                        b.timer = b.phase == 2 ? 1.2f : 1.8f;
                        if (b.count % 3 == 0) { b.state = 1; b.timer = 0.6f; }                       // после трёх колец — рывок
                        else if (b.phase >= 1 && b.count % 4 == 0 && aliveHelpers < 2) spawnEnemy(EnemyKind::Bat, {t.pos.x, t.pos.y - 40});
                    }
                } else if (b.state == 1) {                        // замирает и целится
                    body.vel = {};
                    if (b.timer <= 0) { const float d = std::max(1.f, std::hypot(hc.x - t.pos.x, hc.y - 28 - t.pos.y)); body.vel = {(hc.x - t.pos.x) / d * dashSpeed, (hc.y - t.pos.y + 28) / d * dashSpeed}; b.state = 2; b.timer = 0.7f; }
                } else {                                          // рывок
                    if (b.timer <= 0) { b.state = 0; b.timer = 1.f; }
                }
                t.pos.x = std::clamp(t.pos.x, b.home.x - 140.f, b.home.x + 140.f);
                t.pos.y = std::clamp(t.pos.y, b.home.y - 80.f, b.home.y + 36.f);
                break;
            }
        }
    });
}

}  // namespace game
