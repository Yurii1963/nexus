// Компоненты — «ярлыки с данными», которые мы вешаем на объекты мира (сущности).
// Объект сам по себе пустой; герой — это сущность с Transform2D, Sprite, Body2D, Collider2D и Player.
#pragma once
#include "Common.h"

namespace game {

struct Player {
    int hp = 5, maxHp = 5;
    int facing = 1;                 // 1 — вправо, -1 — влево
    float invuln = 0;               // секунды неуязвимости после удара
    float attackT = -1;             // время с начала удара; < 0 — не бьёт
    float attackCd = 0;
    float coyote = 0;               // «время прощения» — можно прыгнуть сразу после схода с края
    float jumpBuf = 0;              // «запомненное» нажатие прыжка
    float light = 100, maxLight = 100;   // энергия света для Спалаха
    float flashCd = 0;
    Vec2 respawn;                   // где возрождаться (чекпоинт)
    bool jumpWasHeld = false;
};

enum class EnemyKind { Slime, Bat, Ghost };
struct Enemy {
    EnemyKind kind = EnemyKind::Slime;
    int hp = 2, damage = 1;
    float dir = -1;                 // направление движения
    float hurt = 0;                 // мигание после попадания
    float stun = 0;                 // оглушение от Спалаха
    float timer = 0;                // универсальный таймер поведения
    float lastX = -1e9f;
    Vec2 home;                      // где родился (для летающих)
    Vec2 target;                    // куда летит (бросок мыши)
    float aux = 0;                  // второй таймер
    int state = 0;
};

enum class PickupKind { Spark, Shard, Orb, Heart };
struct Pickup { PickupKind kind = PickupKind::Spark; float bob = 0; };

struct Hazard { int damage = 1; };                       // шипы
struct Checkpoint { bool active = false; };
struct ExitDoor { bool open = true; };
struct Npc { std::string dialog; bool autoTrigger = false; bool done = false; };
struct Projectile { Vec2 vel; int damage = 1; float life = 4; };   // вражеский сгусток тумана

enum class BossKind { Miller, Queen, Keeper };
struct Boss {
    BossKind kind = BossKind::Miller;
    int hp = 20, maxHp = 20;
    int phase = 0;
    float timer = 0, hurt = 0, stun = 0;
    int state = 0;
    float dir = -1;
    bool active = false;            // начинает драться, когда герой входит на арену
    Vec2 home;
    bool aux_ = false;
    int count = 0;
};

}  // namespace game
