// Герой: управление, прыжок, удар мечом, Спалах света, получение урона.
#include "Game.h"

namespace game {

static bool anyDown(const Input& in, std::initializer_list<int> keys) { for (int k : keys) if (in.isDown(k)) return true; return false; }
static bool anyPressed(const Input& in, std::initializer_list<int> keys) { for (int k : keys) if (in.pressed(k)) return true; return false; }

void Game::updatePlayer(float dt, const Input& in) {
    if (hero == kNullEntity) return;
    Player& p = *world.get<Player>(hero);
    Body2D& b = *world.get<Body2D>(hero);
    Transform2D& t = *world.get<Transform2D>(hero);
    Sprite& s = *world.get<Sprite>(hero);
    Animator& a = *world.get<Animator>(hero);
    physics.gravity.y = num("physics.gravity", 900);

    // ---- таймеры
    p.invuln = std::max(0.f, p.invuln - dt);
    p.attackCd = std::max(0.f, p.attackCd - dt);
    p.flashCd = std::max(0.f, p.flashCd - dt);
    p.light = std::min(p.maxLight, p.light + num("flash.regen", 5) * dt);

    // ---- ввод
    float move = (anyDown(in, {Key::Right, 'D'}) ? 1.f : 0.f) - (anyDown(in, {Key::Left, 'A'}) ? 1.f : 0.f);
    const bool jumpPressed = anyPressed(in, {Key::Space, Key::Up, 'W'});
    const bool jumpHeld = anyDown(in, {Key::Space, Key::Up, 'W'});
    const bool knockedBack = p.invuln > num("hero.knockbackTime", 1.0);      // сразу после удара управлять нельзя

    if (!knockedBack) {
        if (move != 0) p.facing = move > 0 ? 1 : -1;
        const float speed = num("hero.speed", 110);
        const bool attacking = p.attackT >= 0 && b.onGround;
        b.vel.x = move * speed * (attacking ? 0.35f : 1.f);
    }

    // ---- прыжок: «время койота» и запоминание нажатия делают управление мягче
    p.coyote = b.onGround ? 0.1f : p.coyote - dt;
    p.jumpBuf = jumpPressed ? 0.12f : p.jumpBuf - dt;
    if (!knockedBack && p.jumpBuf > 0 && p.coyote > 0) {
        b.vel.y = -num("hero.jump", 340);
        p.jumpBuf = 0; p.coyote = 0;
        play(sfx.jump, 0.7f);
        fx.burst({t.pos.x, t.pos.y}, 4, {200, 200, 210, 255}, 30, 0.3f, 60, 2);
    }
    if (!jumpHeld && b.vel.y < -110.f && !knockedBack) b.vel.y = -110.f;     // отпустили кнопку — прыжок ниже

    // ---- удар и спалах
    if (anyPressed(in, {'Z', 'X', 'J'}) && p.attackT < 0 && p.attackCd <= 0 && !knockedBack) swingSword();
    if (anyPressed(in, {'C', 'K'})) doFlash();
    if (p.attackT >= 0) {
        p.attackT += dt;
        if (p.attackT >= 0.07f && p.attackT <= 0.2f) {                       // «активные» кадры: меч выставлен вперёд
            const Vec2 c{t.pos.x + p.facing * 16.f, t.pos.y - 12.f};
            const Vec2 half{15.f, 11.f};
            auto inReach = [&](Vec2 pos, Vec2 h) { return std::abs(pos.x - c.x) < half.x + h.x && std::abs(pos.y - c.y) < half.y + h.y; };
            world.each<Enemy, Transform2D, Collider2D>([&](Entity e, Enemy& en, Transform2D& et, Collider2D& ec) {
                if (std::find(hitThisSwing_.begin(), hitThisSwing_.end(), e) != hitThisSwing_.end()) return;
                if (inReach({et.pos.x + ec.offset.x, et.pos.y + ec.offset.y}, ec.half)) { hitThisSwing_.push_back(e); damageEnemy(e, 1, float(p.facing)); }
            });
            world.each<Boss, Transform2D, Collider2D>([&](Entity e, Boss&, Transform2D& et, Collider2D& ec) {
                if (std::find(hitThisSwing_.begin(), hitThisSwing_.end(), e) != hitThisSwing_.end()) return;
                if (inReach({et.pos.x + ec.offset.x, et.pos.y + ec.offset.y}, ec.half)) { hitThisSwing_.push_back(e); damageBoss(e, 1); }
            });
            world.each<Projectile, Transform2D>([&](Entity e, Projectile&, Transform2D& pt) {       // мечом можно разбить сгусток тумана
                if (inReach(pt.pos, {5, 5})) { fx.burst(pt.pos, 8, {200, 160, 255, 255}, 50, 0.4f, 0, 2); world.destroy(e); play(sfx.hit, 0.6f); }
            });
        }
        if (p.attackT >= 0.28f) { p.attackT = -1; p.attackCd = num("hero.attackCooldown", 0.12); }
    }

    // ---- анимация
    if (p.attackT < 0) {
        if (!b.onGround) a.play(b.vel.y < 0 ? "jump" : "fall");
        else a.play(std::abs(b.vel.x) > 1.f ? "run" : "idle");
    }
    s.flipX = p.facing < 0;
    s.tint.a = (p.invuln > 0 && int(time * 20) % 2 == 0) ? 90 : 255;           // мигание после удара
}

void Game::swingSword() {
    Player& p = *world.get<Player>(hero);
    p.attackT = 0;
    hitThisSwing_.clear();
    world.get<Animator>(hero)->play("attack", true);
    play(sfx.swing, 0.7f);
}

void Game::doFlash() {
    Player& p = *world.get<Player>(hero);
    const Transform2D& t = *world.get<Transform2D>(hero);
    const float cost = num("flash.cost", 25);
    if (p.flashCd > 0) return;
    if (p.light < cost) { banner("Мало світла — шукайте сфери", 1.2f); return; }
    p.light -= cost; p.flashCd = 0.5f; flashReveal = 0.8f;
    const float radius = num("flash.radius", 80);
    const Vec2 c{t.pos.x, t.pos.y - 12};
    fx.ring(c, radius, {190, 230, 255, 255}); fx.shake(2);
    play(sfx.flash);
    const float stun = num("flash.stun", 2.5);
    world.each<Enemy, Transform2D>([&](Entity, Enemy& en, Transform2D& et) {
        if (std::hypot(et.pos.x - c.x, et.pos.y - 12 - c.y) < radius + 8) { en.stun = stun; fx.burst(et.pos, 8, {200, 235, 255, 255}, 40, 0.4f, 0, 2); }
    });
    world.each<Boss, Transform2D>([&](Entity, Boss& b, Transform2D& bt) {
        if (b.active && std::hypot(bt.pos.x - c.x, bt.pos.y - 24 - c.y) < radius + 40) b.stun = std::max(b.stun, num("flash.bossStun", 1.2));
    });
    world.each<Projectile, Transform2D>([&](Entity e, Projectile&, Transform2D& pt) {
        if (std::hypot(pt.pos.x - c.x, pt.pos.y - c.y) < radius) { fx.burst(pt.pos, 6, {220, 200, 255, 255}, 40, 0.4f, 0, 2); world.destroy(e); }
    });
}

void Game::healHero(int amount) {
    Player& p = *world.get<Player>(hero);
    p.hp = std::min(p.maxHp, p.hp + amount);
    play(sfx.heal);
    const Transform2D& t = *world.get<Transform2D>(hero);
    fx.burst({t.pos.x, t.pos.y - 14}, 12, {255, 120, 150, 255}, 50, 0.6f, -20, 2);
}

void Game::hurtHero(int damage, Vec2 from) {
    if (state != State::Playing) return;
    Player& p = *world.get<Player>(hero);
    if (p.invuln > 0) return;
    Transform2D& t = *world.get<Transform2D>(hero);
    Body2D& b = *world.get<Body2D>(hero);
    p.hp -= damage;
    p.invuln = num("hero.invuln", 1.4);
    const float dir = t.pos.x >= from.x ? 1.f : -1.f;
    b.vel = {dir * 140.f, -170.f};
    fx.burst({t.pos.x, t.pos.y - 14}, 10, {235, 70, 90, 255}, 80, 0.5f, 200, 2);
    fx.shake(4);
    play(sfx.hurt);
    if (p.hp <= 0) killHero();
}

void Game::killHero() {
    if (state == State::Dead) return;
    Transform2D& t = *world.get<Transform2D>(hero);
    state = State::Dead; deadT = 0;
    ++levelDeaths;
    play(sfx.kill);
    fx.burst({t.pos.x, t.pos.y - 14}, 30, {240, 240, 255, 255}, 110, 0.9f, 120, 3);
    fx.shake(6);
    world.get<Sprite>(hero)->visible = false;
}

}  // namespace game
