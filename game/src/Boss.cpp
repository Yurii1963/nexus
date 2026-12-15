// Боссы. (Заготовка: настоящие боссы добавляются на следующем этапе.)
#include "Game.h"

namespace game {

Entity Game::spawnBoss(BossKind, Vec2) { return kNullEntity; }
void Game::updateBoss(float) {}
bool Game::damageBoss(Entity, int) { return false; }

}  // namespace game
