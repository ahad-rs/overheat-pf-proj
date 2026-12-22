// [INFO] player.h - player state and the movement/physics interface.
#ifndef OVERHEAT_PLAYER_H
#define OVERHEAT_PLAYER_H
#include "raylib.h"
// [NOTE] Physics box size in pixels; art.c draws a matching 40x64 sprite.
#define PLAYER_W 40.0f
#define PLAYER_H 64.0f
// [INFO] Seconds K must be held before a burst is ready to release.
#define BURST_CHARGE_TIME 0.38f
typedef struct {
  Rectangle box; // [INFO] Position and size in world pixels.
  Vector2 vel;   // [INFO] Pixels per second.
  // [INFO] Movement and state flags.
  // [FIXME] `jumpHeld` is never read or written; remove it or use it.
  bool facingRight, grounded, jumpHeld, jumpCut;
  bool charging, overheated, burstRising, wallJumping, jumpFalling;
  // [INFO] Timers, all in seconds except `heat` (0-100) and `charge`.
  float charge, heat, coyote, jumpBuffer, wallGrace, wallJumpTime;
  int lastWall;           // [INFO] Side of the last wall touched (-1 or +1).
  int airJumps, collected; // [INFO] Air jumps left; crystals collected.
} Player;
extern Player player;
// [INFO] Resets the player to the level's spawn point.
void Player_Reset(void);
// [INFO] Records a jump key press; call once per rendered frame.
void Player_QueueJump(void);
// [INFO] Runs one fixed physics step.
void Player_Update(float dt);
// [INFO] Removes heat (clamped at 0).
void Player_CoolDown(float amount);
#endif
