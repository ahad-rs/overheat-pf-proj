#ifndef ART_H
#define ART_H
#include "raylib.h"
#include <stdbool.h>

// The player is a 40x64 physics box but is drawn as a rounded square.
// ArtPlayer is just a snapshot of the state the drawing needs.
typedef struct {
  Rectangle box;
  Vector2 velocity; // px/s, drives squash and tilt
  bool grounded;
  bool facingRight;
  bool hot;          // overheated, tints the body red
  bool chargedFlash; // burst is ready
} ArtPlayer;

// once per rendered frame, not per physics step
void Art_UpdatePlayerAnim(bool grounded, float vx, float dt);
// inside BeginMode2D/EndMode2D
void Art_DrawPlayer(const ArtPlayer *player);
#endif
