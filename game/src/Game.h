// Главный класс игры: состояние, уровень, объекты мира, обновление и рисование.
// Логика разнесена по файлам:  Game.cpp (общее, меню, рисование)  Player.cpp (герой)  Enemies.cpp (враги)  Boss.cpp (боссы)
#pragma once
#include "Assets.h"
#include "Components.h"
#include "Dialogue.h"
#include "Effects.h"
#include "Level.h"

namespace game {

enum class State { Title, Playing, Dialogue, Dead, LevelDone, Ending, Paused };

struct SaveData {
    int level = 0;            // с какого уровня продолжать (0..)
    int shardsMask = 0;       // какие осколки собраны (бит = номер уровня)
    int sparks = 0;
    int maxHp = 5;
    int deaths = 0;
    int choice = 0;           // финальный выбор: 0 — ещё нет, 1 — свет, 2 — тишина
};

constexpr int kLevelCount = 10;

class Game {
public:
    Game(Assets& assets, AudioMixer& mixer);

    void update(float dt, const Input& in);
    void draw(Image& frame);

    // ---- управление игрой (используются и меню, и тесты)
    void newGame();
    bool continueGame();
    bool startLevel(int index);
    void saveGame() const;
    bool hasSave() const;
    void toTitle();
    void debugTeleport(int tileX);                // только для проверки уровней (--x)
    bool wantsQuit = false;

    // ---- всё, что есть в игре, лежит в открытых полях: так проще читать и проверять тестами
    Assets& assets;
    AudioMixer& mixer;
    Registry world;
    Entity hero = kNullEntity, companion = kNullEntity;
    PhysicsWorld2D physics;
    Camera2D cam;
    LevelDef level;
    int levelIndex = 0;
    State state = State::Title;
    SaveData save;
    DialogueBox dialogue;
    Effects fx;
    std::shared_ptr<TileMap> tilemap;

    // статистика текущего уровня
    int sparksInLevel = 0, sparksGot = 0, levelDeaths = 0;
    float levelTime = 0, time = 0;
    bool shardTaken = false;

    // ---- действия героя (Player.cpp)
    void updatePlayer(float dt, const Input& in);
    void hurtHero(int damage, Vec2 from);
    void healHero(int amount);
    void killHero();
    void doFlash();
    void swingSword();

    // ---- враги (Enemies.cpp)
    Entity spawnEnemy(EnemyKind k, Vec2 feet);
    void updateEnemies(float dt);
    void updateProjectiles(float dt);
    bool damageEnemy(Entity e, int dmg, float knockDir);
    void spawnProjectile(Vec2 from, Vec2 vel);

    // ---- боссы (Boss.cpp)
    Entity spawnBoss(BossKind k, Vec2 feet);
    void updateBoss(float dt);
    bool damageBoss(Entity e, int dmg);

    // ---- вспомогательное
    bool solidAtPixel(float x, float y) const { return level.solid(int(std::floor(x / kTile)), int(std::floor(y / kTile))); }
    float flashReveal = 0;           // сколько ещё секунд свет Спалаха освещает пещеру
    void banner(const std::string& text, float seconds = 2.5f);
    void play(const std::shared_ptr<AudioClip>& c, float vol = 1.f) { if (c) mixer.play(c, vol); }
    float num(const std::string& path, double def) const { return float(assets.balance.num(path, def)); }

    // звуки (создаются при запуске из простых волн; музыка — из WAV в assets/audio)
    struct Sfx { std::shared_ptr<AudioClip> jump, swing, hit, kill, hurt, spark, shard, flash, check, door, heal, boom; } sfx;
    void makeSounds();
    void playMusic(const std::string& name);

    float bannerT = 0; std::string bannerText;
    float deadT = 0;
    bool pendingLevelDone = false;
    int menuSel = 0;
    float endingT = 0;
    float introT = 0;                // «заставка» названия уровня
    AudioMixer::Handle musicHandle = 0;
    std::string musicName;

private:
    void spawnLevel();
    void updateWorld(float dt, const Input& in);
    void updateCamera(float dt, bool snap);
    void handleInteractions(float dt, const Input& in);
    void onCommand(const std::string& cmd);
    void finishLevel();
    void drawWorld(Image& frame);
    void drawHud(Image& frame);
    void drawTitle(Image& frame);
    void drawCentered(Image& frame, const std::string& s, int y, Color c, int scale = 1);
    void setupBackground();

    std::vector<std::shared_ptr<Image>> bg_;
    float bgFactor_[3] = {0.08f, 0.25f, 0.5f};
    Vec2 camTopLeft_;
    std::vector<Entity> hitThisSwing_;
    Entity boss_ = kNullEntity;
    int voiceHandle = 0;                         // играющая сейчас озвучка реплики
};

}  // namespace game
