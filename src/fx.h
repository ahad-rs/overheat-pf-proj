#ifndef FX_H
#define FX_H

#include "raylib.h"

// Any numeric field left at 0 falls back to the defaults in fx.c, so this
// works fine with designated initializers.
typedef struct {
  Vector2 center;
  Vector2 spread; // random +/- around center
  Vector2 drift;  // base velocity
  Vector2 jitter; // random +/- on top of drift
  int count;
  float sizeMin, sizeMax;
  float heightScale; // below 1 = flattened
  float lifeMin, lifeMax;
} DustBurst;

void Fx_Load(void); // texture is optional
void Fx_Unload(void);
// call whenever a level (re)starts
void Fx_Reset(void);
void Fx_Dust(DustBurst burst);
// also spawns speed rings when the player is fast
void Fx_Tick(float dt, Vector2 position, Vector2 velocity);
// inside BeginMode2D
void Fx_Draw(void);
// radial burst, separate from the dust pool
void Fx_Death(Vector2 center);

#endif
