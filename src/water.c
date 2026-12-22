#include "game.h"

// speed after t seconds is WATER_SPEED + WATER_GROWTH * t
#define WATER_SPEED 170.0f
#define WATER_GROWTH 50.0f
WaterBoss water;

// reads player.box, so Player_Reset goes first
void Water_Reset(void) { water = (WaterBoss){player.box.x - 360, 0}; }

bool Water_Update(float dt) {
  water.seconds += dt;
  water.x += (WATER_SPEED + WATER_GROWTH * water.seconds) * dt;
  Rectangle boss = {water.x - 80, -10000, 80, 20000};
  // caught by the water, or fell 300 px below the map.
  // level.height > 0 so we don't die forever when no level is loaded
  if (CheckCollisionRecs(player.box, boss) ||
      (player.box.y > level.height + 300 && level.height > 0)) {
    PlayerDied();
    return true;
  }
  return false;
}
