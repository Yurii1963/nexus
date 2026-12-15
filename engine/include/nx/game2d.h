#pragma once
#include <memory>
#include <string>
#include <vector>

#include "nx/ecs.h"
#include "nx/image.h"
#include "nx/math.h"

namespace nx {

struct IRect { int x = 0, y = 0, w = 0, h = 0; };

// ---------------------------------------------------------------- спрайт-лист (экспорт NEXUS Studio: .png + .json)
struct SheetFrame { IRect rect; int durationMs = 100; };
struct SheetClip { std::string name; int from = 0, to = 0; bool loop = true; };
struct SpriteSheet {
    std::shared_ptr<Image> image;
    std::vector<SheetFrame> frames;
    std::vector<SheetClip> clips;
    Vec2 pivot;                  ///< от левого верхнего угла ячейки, в пикселях
    float pixelsPerUnit = 100;
    int clipIndex(const std::string& name) const;
};
/// Читает <name>.json, который пишет «Экспорт для игры» в NEXUS Studio, и картинку рядом с ним.
std::shared_ptr<SpriteSheet> loadSpriteSheet(const std::string& jsonPath, std::string* err = nullptr);
/// Разбор уже прочитанных данных (для тестов и встроенных ресурсов).
std::shared_ptr<SpriteSheet> parseSpriteSheet(const std::string& jsonText, std::shared_ptr<Image> image, std::string* err = nullptr);

// ---------------------------------------------------------------- компоненты
struct Transform2D { Vec2 pos; float rotation = 0; Vec2 scale{1, 1}; };

struct Sprite {
    std::shared_ptr<Image> tex;
    IRect src;                    ///< часть текстуры
    Vec2 pivot;                   ///< точка привязки внутри src (px)
    int layer = 0;                ///< больше — рисуется поверх
    bool flipX = false;
    Color tint{255, 255, 255, 255};
    bool visible = true;
};

struct Animator {
    std::shared_ptr<SpriteSheet> sheet;
    int clip = 0;
    float time = 0;               ///< секунды с начала клипа
    float speed = 1;
    bool playing = true;
    bool finished = false;        ///< true, когда клип без цикла дошёл до конца
    void play(const std::string& name, bool restart = false);
};

struct Body2D {
    Vec2 vel;
    float gravityScale = 1;
    bool kinematic = false;       ///< двигается только скоростью, гравитации и выталкивания нет
    bool onGround = false;        ///< выставляется физикой каждый шаг
};

struct Collider2D {
    Vec2 half{8, 8};              ///< половина размера
    Vec2 offset;
    bool trigger = false;         ///< не мешает движению, только сообщает о пересечении
    std::uint32_t layer = 1, mask = 0xFFFFFFFFu;
};

struct TileMap {
    int w = 0, h = 0, tileSize = 16;
    std::vector<int> tiles;       ///< w*h, -1 — пусто
    std::shared_ptr<Image> tileset;
    int columns = 1;
    std::vector<int> solidIds;    ///< номера плиток, через которые нельзя пройти
    int layer = -100;
    Vec2 origin;                  ///< положение левого верхнего угла карты в мире
    int at(int tx, int ty) const { return (tx < 0 || ty < 0 || tx >= w || ty >= h) ? -1 : tiles[std::size_t(ty) * w + tx]; }
    bool isSolid(int tx, int ty) const;
};
/// Формат карты: {"width":W,"height":H,"tileSize":T,"tileset":"файл.png","columns":N,"solid":[ids],"tiles":[...]}
std::shared_ptr<TileMap> loadTileMap(const std::string& jsonPath, std::string* err = nullptr);
std::shared_ptr<TileMap> parseTileMap(const std::string& jsonText, std::shared_ptr<Image> tileset, std::string* err = nullptr);

struct TileMapRef { std::shared_ptr<TileMap> map; };   ///< компонент: карта на сцене

// ---------------------------------------------------------------- системы
struct Contact { Entity a, b; bool trigger; };

struct PhysicsWorld2D {
    Vec2 gravity{0, 900};                 ///< y вниз, единиц в секунду²
    std::vector<Contact> contacts;        ///< пересечения последнего шага (триггеры и столкновения тел)
    /// Один шаг. Ось X и Y решаются раздельно — тело не «залипает» на стыках плиток.
    void step(Registry& r, float dt);
};

void updateAnimators(Registry& r, float dt);

struct Camera2D { Vec2 pos; float zoom = 1; Color clear{20, 22, 30, 255}; bool clearFrame = true; /* false — не стирать кадр (фон уже нарисован) */ };
/// Рисует сцену в кадр: карты, затем спрайты по слоям. Камера смотрит в центр кадра.
void renderScene2D(Registry& r, Image& frame, const Camera2D& cam);

}  // namespace nx
