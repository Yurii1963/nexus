#include "Game.h"

#include <cstdio>
#include <cstdlib>

namespace game {

using Wave = AudioClip::Wave;

// ======================================================================= создание
Game::Game(Assets& a, AudioMixer& m) : assets(a), mixer(m), dialogue(a) {
    bool ok = false;
    const std::string d = assets.readText("dialogs/dialogs.txt", &ok);
    if (ok) dialogue.load(d); else std::fprintf(stderr, "Не найден файл диалогов assets/dialogs/dialogs.txt\n");
    dialogue.onBlip = [this](const Character& c) { mixer.play(AudioClip::tone(c.blip, 0.035f, Wave::Square, 0.07f), 1.f); };
    // Озвучка: если есть файл voice/<диалог>_<номер реплики>.wav — он играет вместе с репликой.
    dialogue.onLine = [this](const std::string& id, int n) {
        auto c = assets.sound("voice/" + id + "_" + std::to_string(n) + ".wav");
        if (c) { if (voiceHandle) mixer.stop(voiceHandle); voiceHandle = mixer.play(c, 1.0f); }
    };
    dialogue.onFinished = [this](const std::string&) {
        if (state != State::Dialogue) return;
        state = State::Playing;
        if (pendingLevelDone) { pendingLevelDone = false; finishLevel(); }
    };
    makeSounds();
    cam.clearFrame = false;
    toTitle();
}

void Game::makeSounds() {
    sfx.jump = AudioClip::tone(300, 0.14f, Wave::Square, 0.2f, 450);
    sfx.swing = AudioClip::tone(520, 0.10f, Wave::Noise, 0.16f);
    sfx.hit = AudioClip::tone(190, 0.10f, Wave::Square, 0.28f, -90);
    sfx.kill = AudioClip::tone(420, 0.22f, Wave::Triangle, 0.32f, -320);
    sfx.hurt = AudioClip::tone(160, 0.25f, Wave::Square, 0.3f, -70);
    sfx.spark = AudioClip::tone(900, 0.08f, Wave::Triangle, 0.28f, 500);
    sfx.shard = AudioClip::tone(500, 0.6f, Wave::Sine, 0.4f, 900);
    sfx.flash = AudioClip::tone(250, 0.4f, Wave::Sine, 0.4f, 800);
    sfx.check = AudioClip::tone(660, 0.25f, Wave::Triangle, 0.3f, 330);
    sfx.door = AudioClip::tone(330, 0.35f, Wave::Triangle, 0.3f, 330);
    sfx.heal = AudioClip::tone(700, 0.3f, Wave::Sine, 0.3f, 400);
    sfx.boom = AudioClip::tone(90, 0.5f, Wave::Noise, 0.4f);
}

void Game::playMusic(const std::string& name) {
    if (name == musicName) return;
    if (musicHandle) mixer.stop(musicHandle);
    musicHandle = 0; musicName = name;
    if (name.empty()) return;
    auto clip = assets.sound("audio/music_" + name + ".wav");
    if (clip) musicHandle = mixer.play(clip, 0.45f, 0, true);
}

void Game::banner(const std::string& text, float seconds) { bannerText = text; bannerT = seconds; }

// ======================================================================= сохранение
static std::string savePath(const Assets& a) { return a.dir() + "/../nexus_adventure_save.json"; }

bool Game::hasSave() const { bool ok = false; readFile(savePath(assets), &ok); return ok; }

void Game::saveGame() const {
    char buf[300];
    std::snprintf(buf, sizeof(buf), "{\"level\":%d,\"shardsMask\":%d,\"sparks\":%d,\"maxHp\":%d,\"deaths\":%d,\"choice\":%d}\n",
                  save.level, save.shardsMask, save.sparks, save.maxHp, save.deaths, save.choice);
    const std::string s = buf;
    writeFile(savePath(assets), std::vector<std::uint8_t>(s.begin(), s.end()));
}

void Game::newGame() { save = SaveData{}; startLevel(0); }

bool Game::continueGame() {
    bool ok = false;
    const auto d = readFile(savePath(assets), &ok);
    if (!ok) return false;
    json::Value v;
    if (!json::parse(std::string(d.begin(), d.end()), v)) return false;
    save = SaveData{};
    save.level = std::clamp(v["level"].integer(0), 0, kLevelCount - 1);
    save.shardsMask = v["shardsMask"].integer(0); save.sparks = std::max(0, v["sparks"].integer(0));
    save.maxHp = std::clamp(v["maxHp"].integer(5), 3, 12); save.deaths = v["deaths"].integer(0); save.choice = v["choice"].integer(0);
    return startLevel(save.level);
}

void Game::toTitle() {
    state = State::Title; menuSel = 0;
    world = Registry{}; hero = companion = boss_ = kNullEntity;
    fx.clear(); fx.fade = 0;
    playMusic("title");
    setupBackground();
}

// ======================================================================= уровень
void Game::debugTeleport(int tileX) {
    if (hero == kNullEntity) return;
    Transform2D& t = *world.get<Transform2D>(hero);
    t.pos.x = float(tileX * kTile + 8);
    for (int y = 0; y < level.height(); ++y) if (level.solid(tileX, y)) { t.pos.y = float(y * kTile); break; }
    world.get<Player>(hero)->respawn = t.pos;
    dialogue.skip();
    state = State::Playing;
    updateCamera(0, true);
}

void Game::setupBackground() {
    bg_.clear();
    const std::string biome = state == State::Title ? "village" : level.biome;
    for (int i = 0; i < 3; ++i) bg_.push_back(assets.image("backgrounds/" + biome + "_" + std::to_string(i) + ".png"));
}

bool Game::startLevel(int index) {
    char name[64];
    std::snprintf(name, sizeof(name), "levels/level%02d.txt", index + 1);
    bool ok = false;
    const std::string text = assets.readText(name, &ok);
    std::string err;
    LevelDef def;
    if (!ok || !parseLevel(text, def, &err)) { std::fprintf(stderr, "Уровень %d: %s\n", index + 1, ok ? err.c_str() : "файл не найден"); return false; }
    level = def; levelIndex = index;
    spawnLevel();
    state = State::Playing;
    setupBackground();
    sparksInLevel = 0;
    for (const auto& r : level.rows) for (char c : r) if (c == 'c') ++sparksInLevel;
    sparksGot = 0; levelDeaths = 0; levelTime = 0; shardTaken = false; pendingLevelDone = false;
    fx.clear(); fx.fade = 1;
    playMusic(level.music);
    introT = 3.f;
    state = State::Playing;
    updateCamera(0, true);
    if (!level.intro.empty() && dialogue.start(level.intro)) state = State::Dialogue;
    return true;
}

static std::shared_ptr<Image> fallbackTiles() {
    auto im = std::make_shared<Image>(64, 16, Color{0, 0, 0, 0});
    const Color cols[4][2] = {{{90, 160, 80, 255}, {110, 80, 55, 255}}, {{110, 80, 55, 255}, {95, 68, 46, 255}}, {{140, 140, 160, 255}, {110, 110, 130, 255}}, {{150, 100, 90, 255}, {120, 80, 72, 255}}};
    for (int t = 0; t < 4; ++t)
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) im->set(t * 16 + x, y, (t == 0 && y < 4) ? cols[t][0] : cols[t][1]);
    return im;
}

static Entity makeSprite(Registry& w, Assets& a, const std::string& sheetName, Vec2 pos, int layer, const std::string& clip) {
    const Entity e = w.create();
    w.add<Transform2D>(e, pos);
    Sprite s; s.layer = layer;
    w.add<Sprite>(e, s);
    Animator& an = w.add<Animator>(e);
    an.sheet = a.sheet(sheetName);
    if (an.sheet) an.play(clip);
    else w.get<Sprite>(e)->visible = false;   // нет картинки — объект невидим, но игра продолжает работать
    return e;
}

void Game::spawnLevel() {
    world = Registry{};
    hero = companion = boss_ = kNullEntity;
    // ---- плитки
    tilemap = std::make_shared<TileMap>();
    tilemap->w = level.width(); tilemap->h = level.height(); tilemap->tileSize = kTile; tilemap->columns = 4;
    tilemap->tileset = assets.image("tiles/" + level.biome + ".png");
    if (!tilemap->tileset) tilemap->tileset = fallbackTiles();
    tilemap->solidIds = {0, 1, 2, 3};
    tilemap->tiles.assign(std::size_t(tilemap->w) * tilemap->h, -1);
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x) {
            int id = -1;
            switch (level.at(x, y)) {
                case '#': id = level.solid(x, y - 1) ? 1 : 0; break;     // верх земли — с травой, глубже — просто земля
                case 'p': id = 2; break;
                case 'W': id = 3; break;
                default: break;
            }
            tilemap->tiles[std::size_t(y) * tilemap->w + x] = id;
        }
    world.add<TileMapRef>(world.create(), tilemap);

    // ---- объекты
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x) {
            const char c = level.at(x, y);
            const Vec2 center{float(x * kTile + kTile / 2), float(y * kTile + kTile / 2)};
            const Vec2 feet{float(x * kTile + kTile / 2), float((y + 1) * kTile)};
            auto trigger = [&](Entity e, Vec2 half, Vec2 off) { Collider2D col; col.half = half; col.offset = off; col.trigger = true; world.add<Collider2D>(e, col); };
            switch (c) {
                case '@': {
                    hero = world.create();
                    world.add<Transform2D>(hero, feet);
                    Sprite s; s.layer = 10; world.add<Sprite>(hero, s);
                    Animator& an = world.add<Animator>(hero); an.sheet = assets.sheet("hero"); if (an.sheet) an.play("idle");
                    world.add<Body2D>(hero);
                    Collider2D col; col.half = {5, 10}; col.offset = {0, -10}; world.add<Collider2D>(hero, col);
                    Player& p = world.add<Player>(hero);
                    p.maxHp = save.maxHp; p.hp = save.maxHp; p.respawn = feet;
                    break;
                }
                case 's': spawnEnemy(EnemyKind::Slime, feet); break;
                case 'b': spawnEnemy(EnemyKind::Bat, center); break;
                case 'g': spawnEnemy(EnemyKind::Ghost, center); break;
                case 'B': {
                    BossKind k = level.boss == "queen" ? BossKind::Queen : (level.boss == "keeper" ? BossKind::Keeper : BossKind::Miller);
                    boss_ = spawnBoss(k, feet);
                    break;
                }
                case 'c': { Entity e = makeSprite(world, assets, "spark", center, 5, "idle"); world.add<Pickup>(e, Pickup{PickupKind::Spark, float(x)}); trigger(e, {6, 6}, {}); break; }
                case 'L': { Entity e = makeSprite(world, assets, "shard", center, 5, "idle"); world.add<Pickup>(e, Pickup{PickupKind::Shard, 0}); trigger(e, {8, 8}, {}); break; }
                case 'o': { Entity e = makeSprite(world, assets, "orb", center, 5, "idle"); world.add<Pickup>(e, Pickup{PickupKind::Orb, float(y)}); trigger(e, {7, 7}, {}); break; }
                case 'h': { Entity e = makeSprite(world, assets, "heart", center, 5, "idle"); world.add<Pickup>(e, Pickup{PickupKind::Heart, float(x)}); trigger(e, {7, 7}, {}); break; }
                case '^': { Entity e = makeSprite(world, assets, "spike", feet, 6, "idle"); world.add<Hazard>(e); trigger(e, {6, 4}, {0, -4}); break; }
                case 'F': { Entity e = makeSprite(world, assets, "flag", feet, 3, "off"); world.add<Checkpoint>(e); trigger(e, {8, 16}, {0, -16}); break; }
                case '>': {
                    Entity e = makeSprite(world, assets, "door", feet, 3, level.boss.empty() ? "open" : "closed");
                    world.add<ExitDoor>(e, ExitDoor{level.boss.empty()});
                    trigger(e, {10, 16}, {0, -16});
                    break;
                }
                default:
                    if (c >= '1' && c <= '9') {
                        const NpcDef& nd = level.npcs.at(c);
                        Entity e = (nd.sprite == "-") ? world.create() : makeSprite(world, assets, nd.sprite, feet, 4, "idle");
                        if (nd.sprite == "-") world.add<Transform2D>(e, feet);
                        world.add<Npc>(e, Npc{nd.dialog, nd.autoTrigger, false});
                    }
                    break;
            }
        }
    // ---- спутник Светлик
    if (hero != kNullEntity) {
        const Vec2 hp = world.get<Transform2D>(hero)->pos;
        companion = makeSprite(world, assets, "firefly", {hp.x - 14, hp.y - 30}, 12, "idle");
    }
}

// ======================================================================= обновление
void Game::update(float dt, const Input& in) {
    time += dt;
    fx.update(dt);
    fx.fade = std::max(0.f, fx.fade - dt * 2.f);
    bannerT = std::max(0.f, bannerT - dt);
    const bool accept = in.pressed(Key::Enter) || in.pressed(Key::Space) || in.pressed('Z') || in.pressed('X') || in.pressed('E');
    const bool up = in.pressed(Key::Up) || in.pressed('W'), down = in.pressed(Key::Down) || in.pressed('S');

    switch (state) {
        case State::Title: {
            const int n = hasSave() ? 3 : 2;
            if (up) menuSel = (menuSel + n - 1) % n;
            if (down) menuSel = (menuSel + 1) % n;
            if (accept) {
                const bool cont = hasSave();
                if (menuSel == 0) newGame();
                else if (cont && menuSel == 1) continueGame();
                else wantsQuit = true;
            }
            return;
        }
        case State::Playing: updateWorld(dt, in); break;
        case State::Dialogue: {
            levelTime += 0;   // время уровня во время разговора не идёт
            const std::string cmd = dialogue.update(dt, accept, up, down);
            if (!cmd.empty()) onCommand(cmd);
            Animator* a = world.get<Animator>(companion);
            (void)a;
            updateAnimators(world, dt);
            updateCamera(dt, false);
            break;
        }
        case State::Dead: {
            deadT += dt;
            updateAnimators(world, dt);
            if (deadT > 1.4f) {
                Player* p = world.get<Player>(hero);
                Transform2D* t = world.get<Transform2D>(hero);
                Body2D* b = world.get<Body2D>(hero);
                if (Sprite* sp = world.get<Sprite>(hero)) sp->visible = true;
                if (p && t && b) { p->hp = p->maxHp; p->invuln = 1.5f; p->light = p->maxLight; t->pos = p->respawn; b->vel = {}; p->attackT = -1; }
                state = State::Playing; fx.fade = 1;
                world.each<Projectile>([&](Entity e, Projectile&) { world.destroy(e); });
            }
            break;
        }
        case State::LevelDone:
            if (accept) {
                if (levelIndex + 1 < kLevelCount) startLevel(levelIndex + 1); else toTitle();
            }
            break;
        case State::Ending: {
            endingT += dt;
            if (endingT > 2.f && accept) toTitle();
            break;
        }
        case State::Paused:
            if (up || down) menuSel = 1 - menuSel;
            if (in.pressed(Key::Escape)) state = State::Playing;
            if (accept) { if (menuSel == 0) state = State::Playing; else toTitle(); }
            break;
    }
    if (state == State::Playing && in.pressed(Key::Escape)) { state = State::Paused; menuSel = 0; }
}

void Game::onCommand(const std::string& cmd) {
    if (cmd == "end") { /* просто конец разговора */ }
    else if (cmd == "ending") { state = State::Ending; endingT = 0; saveGame(); }
    else if (cmd == "choice light") { save.choice = 1; }
    else if (cmd == "choice silence") { save.choice = 2; }
    else if (cmd == "heal") { healHero(99); }
    else if (cmd == "shake") { fx.shake(6); play(sfx.boom); }
    else std::fprintf(stderr, "Неизвестная команда диалога: @%s\n", cmd.c_str());
}

void Game::updateWorld(float dt, const Input& in) {
    levelTime += dt;
    introT = std::max(0.f, introT - dt);
    flashReveal = std::max(0.f, flashReveal - dt);
    updatePlayer(dt, in);
    updateEnemies(dt);
    updateProjectiles(dt);
    updateBoss(dt);
    physics.step(world, dt);
    handleInteractions(dt, in);
    updateAnimators(world, dt);
    updateCamera(dt, false);
}

void Game::updateCamera(float dt, bool snap) {
    if (hero == kNullEntity) return;
    const Transform2D& t = *world.get<Transform2D>(hero);
    const Player* p = world.get<Player>(hero);
    const float look = p ? float(p->facing) * 24.f : 0.f;
    const float worldW = float(level.width() * kTile), worldH = float(level.height() * kTile);
    Vec2 target{t.pos.x + look, t.pos.y - 30};
    target.x = worldW <= kViewW ? worldW * 0.5f : std::clamp(target.x, kViewW * 0.5f, worldW - kViewW * 0.5f);
    target.y = worldH <= kViewH ? worldH * 0.5f : std::clamp(target.y, kViewH * 0.5f, worldH - kViewH * 0.5f);
    if (snap) cam.pos = target;
    else { const float k = std::min(1.f, dt * 7.f); cam.pos.x += (target.x - cam.pos.x) * k; cam.pos.y += (target.y - cam.pos.y) * k; }
}

// ======================================================================= взаимодействия
static bool boxHit(Registry& w, Entity a, Entity b) {
    const Transform2D *ta = w.get<Transform2D>(a), *tb = w.get<Transform2D>(b);
    const Collider2D *ca = w.get<Collider2D>(a), *cb = w.get<Collider2D>(b);
    if (!ta || !tb || !ca || !cb) return false;
    return std::abs((ta->pos.x + ca->offset.x) - (tb->pos.x + cb->offset.x)) < ca->half.x + cb->half.x &&
           std::abs((ta->pos.y + ca->offset.y) - (tb->pos.y + cb->offset.y)) < ca->half.y + cb->half.y;
}

void Game::handleInteractions(float dt, const Input& in) {
    if (hero == kNullEntity) return;
    Player& pl = *world.get<Player>(hero);
    const Transform2D& ht = *world.get<Transform2D>(hero);

    // сбор предметов
    world.each<Pickup, Transform2D>([&](Entity e, Pickup& pk, Transform2D& t) {
        pk.bob += dt;
        if (!boxHit(world, hero, e)) return;
        switch (pk.kind) {
            case PickupKind::Spark:
                ++save.sparks; ++sparksGot; play(sfx.spark, 0.6f); fx.burst(t.pos, 6, {255, 225, 120, 255}, 40, 0.4f, 0, 2);
                if (save.sparks % 50 == 0 && save.maxHp < 8) { ++save.maxHp; ++pl.maxHp; pl.hp = pl.maxHp; banner("+1 сердце за 50 іскор!"); play(sfx.heal); }
                break;
            case PickupKind::Shard:
                save.shardsMask |= (1 << levelIndex); shardTaken = true; play(sfx.shard); fx.burst(t.pos, 30, {180, 230, 255, 255}, 90, 0.9f, 0, 3);
                { int n = 0; for (int i = 0; i < 10; ++i) if (save.shardsMask & (1 << i)) ++n; banner("Осколок світла " + std::to_string(n) + " з 5", 3.f); }
                break;
            case PickupKind::Orb:
                pl.light = std::min(pl.maxLight, pl.light + 40.f); play(sfx.heal, 0.6f); fx.burst(t.pos, 10, {160, 220, 255, 255}, 50, 0.5f, 0, 2);
                break;
            case PickupKind::Heart:
                if (pl.hp >= pl.maxHp) return;      // сердце не берём, пока здоровье полное
                healHero(1);
                break;
        }
        world.destroy(e);
    });

    // шипы и враги
    world.each<Hazard, Transform2D>([&](Entity e, Hazard& hz, Transform2D& t) { if (boxHit(world, hero, e)) hurtHero(hz.damage, t.pos); });
    world.each<Enemy, Transform2D>([&](Entity e, Enemy& en, Transform2D& t) {
        if (en.stun <= 0 && en.hp > 0 && boxHit(world, hero, e)) hurtHero(en.damage, t.pos);
    });

    // чекпоинты
    world.each<Checkpoint, Transform2D>([&](Entity e, Checkpoint& cp, Transform2D& t) {
        if (cp.active || !boxHit(world, hero, e)) return;
        cp.active = true; pl.respawn = t.pos; play(sfx.check); banner("Чекпоінт", 1.5f);
        fx.burst({t.pos.x, t.pos.y - 24}, 14, {255, 220, 120, 255}, 60, 0.6f, 0, 2);
        if (Animator* a = world.get<Animator>(e)) a->play("on");
        pl.hp = std::min(pl.maxHp, pl.hp + 1);
    });

    // дверь выхода
    world.each<ExitDoor, Transform2D>([&](Entity e, ExitDoor& d, Transform2D&) {
        if (!d.open || !boxHit(world, hero, e) || pendingLevelDone) return;
        play(sfx.door);
        if (!level.outro.empty() && dialogue.start(level.outro)) { state = State::Dialogue; pendingLevelDone = true; }
        else finishLevel();
    });

    // персонажи и триггеры диалогов
    world.each<Npc, Transform2D>([&](Entity e, Npc& n, Transform2D& t) {
        const bool near = std::abs(t.pos.x - ht.pos.x) < (n.autoTrigger ? 14.f : 30.f) && std::abs(t.pos.y - ht.pos.y) < 32.f;
        if (!near || state != State::Playing) return;
        if (n.autoTrigger) { if (!n.done) { n.done = true; if (dialogue.start(n.dialog)) state = State::Dialogue; } }
        else if (in.pressed('E') || in.pressed(Key::Enter)) { if (dialogue.start(n.dialog)) state = State::Dialogue; }
    });

    // Светлик летит рядом с героем
    if (companion != kNullEntity) {
        Transform2D& ct = *world.get<Transform2D>(companion);
        const Vec2 goal{ht.pos.x - pl.facing * 16.f, ht.pos.y - 34.f + std::sin(time * 3.f) * 4.f};
        const float k = std::min(1.f, dt * 4.f);
        ct.pos.x += (goal.x - ct.pos.x) * k; ct.pos.y += (goal.y - ct.pos.y) * k;
    }

    // падение в пропасть
    if (ht.pos.y > float(level.height() * kTile) + 40.f) {
        Transform2D& t = *world.get<Transform2D>(hero);
        if (pl.hp > 1) { pl.hp -= 1; pl.invuln = 1.2f; t.pos = pl.respawn; world.get<Body2D>(hero)->vel = {}; play(sfx.hurt); fx.fade = 0.7f; }
        else killHero();
    }
}

void Game::finishLevel() {
    if (state == State::Ending) return;
    if (levelIndex >= kLevelCount - 1) { state = State::Ending; endingT = 0; saveGame(); return; }
    save.level = levelIndex + 1;
    save.deaths += levelDeaths;
    saveGame();
    state = State::LevelDone;
}

// ======================================================================= рисование
void Game::drawCentered(Image& frame, const std::string& s, int y, Color c, int scale) {
    const int w = measureText(assets.font, s) * scale;
    drawTextScaled(frame, assets.font, (kViewW - w) / 2, y, s, c, scale);
}

void Game::drawWorld(Image& frame) {
    // фон: три слоя с разной скоростью прокрутки (параллакс)
    bool anyBg = false;
    for (int i = 0; i < 3; ++i) if (i < int(bg_.size()) && bg_[std::size_t(i)]) anyBg = true;
    if (!anyBg) { for (int y = 0; y < frame.h; ++y) fillRect(frame, 0, y, frame.w, 1, {std::uint8_t(30 + y / 6), std::uint8_t(34 + y / 7), std::uint8_t(60 + y / 5), 255}); }
    else {
        fillRect(frame, 0, 0, frame.w, frame.h, {12, 14, 24, 255});
        for (int i = 0; i < 3; ++i)
            if (i < int(bg_.size()) && bg_[std::size_t(i)]) blitTiledX(frame, *bg_[std::size_t(i)], int(camTopLeft_.x * bgFactor_[i]), 0);
    }
    Camera2D c = cam;
    c.pos += fx.shakeOffset();
    c.pos.x = std::floor(c.pos.x); c.pos.y = std::floor(c.pos.y);
    renderScene2D(world, frame, c);
    camTopLeft_ = {c.pos.x - kViewW / 2.f, c.pos.y - kViewH / 2.f};
    fx.draw(frame, camTopLeft_);

    // подсказка «E» над персонажами
    if (state == State::Playing && hero != kNullEntity) {
        const Transform2D& ht = *world.get<Transform2D>(hero);
        world.each<Npc, Transform2D>([&](Entity, Npc& n, Transform2D& t) {
            if (n.autoTrigger || std::abs(t.pos.x - ht.pos.x) > 30.f || std::abs(t.pos.y - ht.pos.y) > 32.f) return;
            drawText(frame, assets.font, int(t.pos.x - camTopLeft_.x) - 10, int(t.pos.y - camTopLeft_.y) - 52 + int(std::sin(time * 6) * 2), "[E]", {255, 235, 140, 255}, true);
        });
    }
    // темнота пещер
    if (level.dark && hero != kNullEntity) {
        const Transform2D& ht = *world.get<Transform2D>(hero);
        const float reveal = std::min(1.f, flashReveal / 0.8f);
        applyDarkness(frame, {ht.pos.x - camTopLeft_.x, ht.pos.y - camTopLeft_.y - 12}, 58.f + reveal * 120.f, 46.f + reveal * 40.f, 0.93f);
    }
}

void Game::drawHud(Image& frame) {
    if (hero == kNullEntity) return;
    const Player& p = *world.get<Player>(hero);
    const BitmapFont& f = assets.font;
    for (int i = 0; i < p.maxHp; ++i) drawText(frame, f, 8 + i * 13, 5, "♥", i < p.hp ? Color{235, 70, 90, 255} : Color{70, 50, 70, 255}, true);
    // шкала света
    fillRect(frame, 8, 22, 64, 5, {20, 20, 40, 220});
    fillRect(frame, 9, 23, int(62.f * p.light / p.maxLight), 3, p.light >= 25.f ? Color{150, 220, 255, 255} : Color{110, 140, 170, 255});
    drawText(frame, f, 76, 17, "C", {170, 200, 230, 255}, true);
    int shards = 0; for (int i = 0; i < 10; ++i) if (save.shardsMask & (1 << i)) ++shards;
    drawText(frame, f, kViewW - 70, 5, "★ " + std::to_string(shards) + "/5", {190, 235, 255, 255}, true);
    drawText(frame, f, kViewW - 70, 19, "• " + std::to_string(save.sparks), {255, 225, 120, 255}, true);
    if (bannerT > 0) drawCentered(frame, bannerText, 38, {255, 240, 190, std::uint8_t(255 * std::min(1.f, bannerT))});
    if (introT > 0 && state != State::Dialogue) drawCentered(frame, level.title, 90, {255, 255, 255, std::uint8_t(255 * std::min(1.f, introT))}, 2);
    // полоса здоровья босса
    world.each<Boss>([&](Entity, Boss& b) {
        if (!b.active || b.hp <= 0) return;
        const int w = 240, x = (kViewW - w) / 2, y = kViewH - 18;
        fillRect(frame, x - 1, y - 1, w + 2, 8, {235, 215, 150, 255});
        fillRect(frame, x, y, w, 6, {30, 20, 30, 255});
        fillRect(frame, x, y, w * b.hp / std::max(1, b.maxHp), 6, {200, 60, 80, 255});
    });
}

void Game::drawTitle(Image& frame) {
    for (int i = 0; i < 3; ++i) if (i < int(bg_.size()) && bg_[std::size_t(i)]) blitTiledX(frame, *bg_[std::size_t(i)], int(time * (4 + i * 8)), 0);
    fillRect(frame, 0, 0, frame.w, frame.h, {10, 12, 30, 90});
    drawCentered(frame, "МАЯК НА КРАЮ ТУМАНУ", 56, {255, 235, 170, 255}, 3);
    drawCentered(frame, "пригода про світло, пам'ять і вибір", 98, {190, 200, 230, 255});
    std::vector<std::string> items{"Нова гра"};
    if (hasSave()) items.push_back("Продовжити");
    items.push_back("Вийти");
    for (std::size_t i = 0; i < items.size(); ++i) {
        const bool sel = int(i) == menuSel;
        drawCentered(frame, (sel ? "▶ " : "  ") + items[i], 150 + int(i) * 20, sel ? Color{255, 230, 120, 255} : Color{200, 205, 225, 255}, 1);
    }
    drawCentered(frame, "←/→ біг   Пробіл стрибок   Z/X удар   C спалах світла   E говорити   Esc пауза", kViewH - 22, {150, 160, 190, 255});
}

void Game::draw(Image& frame) {
    if (state == State::Title) { drawTitle(frame); return; }
    drawWorld(frame);
    drawHud(frame);
    dialogue.draw(frame);
    if (state == State::Paused) {
        fillRect(frame, 0, 0, frame.w, frame.h, {0, 0, 0, 150});
        drawCentered(frame, "ПАУЗА", 90, {255, 235, 170, 255}, 2);
        drawCentered(frame, std::string(menuSel == 0 ? "▶ " : "  ") + "Продовжити", 140, menuSel == 0 ? Color{255, 230, 120, 255} : Color{200, 205, 225, 255});
        drawCentered(frame, std::string(menuSel == 1 ? "▶ " : "  ") + "До меню", 160, menuSel == 1 ? Color{255, 230, 120, 255} : Color{200, 205, 225, 255});
    }
    if (state == State::LevelDone) {
        fillRect(frame, 0, 0, frame.w, frame.h, {0, 0, 0, 170});
        drawCentered(frame, "Рівень пройдено!", 70, {255, 235, 170, 255}, 2);
        drawCentered(frame, level.title, 100, {200, 210, 235, 255});
        drawCentered(frame, "Іскри: " + std::to_string(sparksGot) + " з " + std::to_string(sparksInLevel), 130, {255, 225, 120, 255});
        drawCentered(frame, std::string("Осколок світла: ") + (shardTaken ? "є" : "—"), 150, {190, 235, 255, 255});
        drawCentered(frame, "Смертей: " + std::to_string(levelDeaths), 170, {235, 130, 140, 255});
        drawCentered(frame, "Натисніть Enter", 205, {200, 205, 225, 255});
    }
    if (state == State::Ending) {
        fillRect(frame, 0, 0, frame.w, frame.h, {0, 0, 0, std::uint8_t(std::min(255.f, endingT * 120.f))});
        if (endingT > 1.f) {
            const bool light = save.choice != 2;
            drawCentered(frame, light ? "СВІТЛО" : "ТИША", 60, light ? Color{255, 240, 170, 255} : Color{170, 190, 230, 255}, 3);
            const std::vector<std::string> lines = light
                ? std::vector<std::string>{"Маяк спалахнув, і туман відступив.", "Люди згадали свої імена... і ім'я того, хто їх повернув.", "А десь глибоко в морі щось повільно відкрило очі.", "Але це вже інша історія."}
                : std::vector<std::string>{"Туман лишився. Море спить.", "Села в безпеці, а Тео — лише казка, яку ніхто не пам'ятає.", "Тільки Світлик іноді мерехтить на узбережжі — і не знає чому.", ""};
            for (std::size_t i = 0; i < lines.size(); ++i) drawCentered(frame, lines[i], 120 + int(i) * 18, {220, 225, 240, 255});
            drawCentered(frame, "Дякуємо за гру!  Натисніть Enter", kViewH - 24, {160, 170, 200, 255});
        }
    }
    if (fx.fade > 0) fillRect(frame, 0, 0, frame.w, frame.h, {0, 0, 0, std::uint8_t(255 * std::min(1.f, fx.fade))});
}

}  // namespace game
