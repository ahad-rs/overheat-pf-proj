#ifndef WATER_H
#define WATER_H
#include <stdbool.h>
typedef struct {
  float x;       // leading (right) edge, world x
  float seconds; // since level start, drives the acceleration
} WaterBoss;
extern WaterBoss water;
// 360 px behind the player, so call after Player_Reset
void Water_Reset(void);
// true if the player died this step
bool Water_Update(float dt);
#endif
