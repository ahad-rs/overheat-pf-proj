#include "game.h"
#include "raymath.h"
#include <math.h>
#include <string.h>

// movement tuning, px/s and seconds
#define FALL_GRAV_MULT 1.5f
#define MAX_FALL_SPEED 800.0f
#define FAST_FALL_MULT 5.0f
#define MAX_FAST_FALL 960.0f

// accel/decel are exponential approach rates
#define RUN_MAX_SPEED 640.0f
#define RUN_ACCEL 10.0f
#define RUN_DECEL 10.0f
#define ACCEL_IN_AIR 1.0f
#define DECEL_IN_AIR 0.201f
// TODO: Tune these(changes how easily u get to maxspeed or 0)
#define SNAP_MIN 3.2f
#define SNAP_MAX 3.2f
#define CONSERVE_MOMENTUM true

// jump is defined by height + time to apex, gravity falls out of that
#define JUMP_HEIGHT 112.0f
#define JUMP_TIME_TO_APEX 0.45f
// simple physics derivation
#define GRAVITY (2.0f * JUMP_HEIGHT / (JUMP_TIME_TO_APEX * JUMP_TIME_TO_APEX))
#define JUMP_FORCE (GRAVITY * JUMP_TIME_TO_APEX)
#define JUMP_SPEED_BOOST 16.0f
#define AIR_JUMPS 1
#define JUMP_CUT_GRAV_MULT 4.0f

// a bit of float near the apex
#define HANG_GRAV_MULT 0.5f
#define HANG_THRESHOLD 60.0f
#define HANG_ACCEL_MULT 1.3f
#define HANG_SPEED_MULT 2.0f

#define COYOTE_TIME 0.10f
#define JUMP_BUFFER 0.15f
#define ALLOW_JUMP_WHILE_RISING true

#define WALL_JUMP_FORCE_X 544.0f
#define WALL_JUMP_FORCE_Y 480.0f
#define WALL_JUMP_GRACE 0.1f
#define WALL_JUMP_RUN_LERP 0.5f
#define WALL_JUMP_TIME 0.2f
#define DO_TURN_ON_WALL_JUMP true

#define BOMB_BURST_RISE_GRAVITY 1.0f
#define BOMB_BURST_VERTICAL_IMPULSE 864.0f
#define BOMB_BURST_DIAGONAL_SIDE_IMPULSE 960.0f
#define BOMB_BURST_DIAGONAL_UP_IMPULSE 544.0f
#define BOMB_BURST_MAX_SPEED 1440.0f
#define BOMB_BURST_MIN_CARRY_SPEED 800.0f

#define HEAT_DOUBLE 26.0f
#define HEAT_BURST 42.0f
#define COOL_PER_SEC 8.0f

// collision sweep step, small enough that bursts can't tunnel through walls
#define STEP_SIZE 4.0f

Player player;
static bool jumpQueued;

// sampled once per physics step
typedef struct {
  int moveDir, burstDir;
  bool jumpHeld, burstHeld, fastFall;
} Input;
static Input input;

static bool Solid(Rectangle r) { return Level_TouchesTile(&level, r, '#'); }

static Vector2 Feet(void) {
  return (Vector2){player.box.x + player.box.width / 2,
                   player.box.y + player.box.height};
}

void Player_Reset(void) {
  memset(&player, 0, sizeof player);
  // no spawn in the level -> (64, 64)
  player.box = (Rectangle){level.hasStart ? level.start.x - PLAYER_W / 2 : 64,
                           level.hasStart ? level.start.y - PLAYER_H : 64,
                           PLAYER_W, PLAYER_H};
  player.facingRight = true;
  player.airJumps = AIR_JUMPS;
  jumpQueued = false;
}

// per frame, not per step, or a press on a frame with no physics gets lost
void Player_QueueJump(void) {
  if (IsKeyPressed(KEY_J))
    jumpQueued = true;
}

void Player_CoolDown(float amount) {
  player.heat = Clamp(player.heat - amount, 0, 100);
}

static void AddHeat(float amount) {
  player.heat = Clamp(player.heat + amount, 0, 100);
  // recovers at 40, see CountDownTimers
  if (player.heat >= 100)
    player.overheated = true;
}

static void MoveAxis(float distance, bool horizontal) {
  while (fabsf(distance) > 0.0001f) {
    float step = Clamp(distance, -STEP_SIZE, STEP_SIZE);
    Rectangle next = player.box;
    if (horizontal)
      next.x += step;
    else
      next.y += step;
    if (Solid(next)) {
      if (horizontal) {
        player.vel.x = 0;
      } else {
        if (step > 0) {
          // only hard landings kick up dust
          if (player.vel.y > 300) {
            events.land = true;
            events.landPos = Feet();
          }
          player.grounded = true;
          player.airJumps = AIR_JUMPS;
        }
        player.vel.y = 0;
      }
      break;
    }
    player.box = next;
    distance -= step;
  }
}

// -1 wall on the left, +1 right, 0 none. left wins in a one tile gap
static int TouchingWall(void) {
  Rectangle probe = player.box;
  probe.x -= 2;
  if (Solid(probe))
    return -1;
  probe.x += 4;
  if (Solid(probe))
    return 1;
  return 0;
}

static void Jump(bool fromGround) {
  player.vel.y = -JUMP_FORCE;
  if (fromGround) {
    player.vel.x += input.moveDir * JUMP_SPEED_BOOST;
    events.groundJump = true;
    events.jumpPos = Feet();
  }
  player.jumpCut = false;
  player.jumpFalling = false;
  player.burstRising = false;
  player.wallJumping = false;
  player.grounded = false;
  // otherwise one press could fire twice
  player.coyote = 0;
  player.jumpBuffer = 0;
  events.jump = true;
}

static void Burst(void) {
  // UpdateBurstCharge checks this too, but keep it
  if (player.overheated)
    return;
  int dir = input.burstDir;
  player.vel.y =
      dir ? -BOMB_BURST_DIAGONAL_UP_IMPULSE : -BOMB_BURST_VERTICAL_IMPULSE;
  if (dir) {
    // only keep existing speed if we're already going that way, fast
    if (player.vel.x * dir <= 0.0f ||
        fabsf(player.vel.x) < BOMB_BURST_MIN_CARRY_SPEED)
      player.vel.x = 0.0f;
    player.vel.x = Clamp(player.vel.x + dir * BOMB_BURST_DIAGONAL_SIDE_IMPULSE,
                         -BOMB_BURST_MAX_SPEED, BOMB_BURST_MAX_SPEED);
    player.facingRight = dir > 0;
  }
  player.burstRising = true;
  player.wallJumping = false;
  player.grounded = false;
  player.jumpCut = false;
  player.jumpFalling = false;
  player.coyote = 0;
  AddHeat(HEAT_BURST);
  events.burst = true;
  events.burstPos =
      (Vector2){player.box.x + PLAYER_W / 2, player.box.y + PLAYER_H / 2};
}

static void ReadInput(void) {
  bool left = IsKeyDown(KEY_A);
  bool right = IsKeyDown(KEY_D);
  // both held cancels out
  input.moveDir = (int)right - (int)left;
  // ...but burst prefers left
  input.burstDir = left ? -1 : right ? 1 : 0;
  input.jumpHeld = IsKeyDown(KEY_J);
  input.burstHeld = IsKeyDown(KEY_K);
  input.fastFall = IsKeyDown(KEY_S);
  // facing stays locked during a wall jump
  if (input.moveDir && !player.wallJumping)
    player.facingRight = input.moveDir > 0;
}

static void CountDownTimers(float dt) {
  Player_CoolDown(COOL_PER_SEC * dt);
  if (player.overheated && player.heat <= 40)
    player.overheated = false;
  if (player.grounded)
    player.coyote = COYOTE_TIME;
  else
    player.coyote = fmaxf(0, player.coyote - dt);
  int wall = TouchingWall();
  if (wall) {
    player.wallGrace = WALL_JUMP_GRACE;
    player.lastWall = wall;
  } else
    player.wallGrace = fmaxf(0, player.wallGrace - dt);
  if (jumpQueued) {
    player.jumpBuffer = JUMP_BUFFER;
    jumpQueued = false;
  } else
    player.jumpBuffer = fmaxf(0, player.jumpBuffer - dt);
}

static void HandleJumpButton(void) {
  if (player.jumpBuffer > 0) {
    // ground, then wall, then air
    if (player.coyote > 0) {
      Jump(true);
    } else if (player.wallGrace > 0 && !player.grounded) {
      // lastWall covers the case where we just slipped off
      int away = TouchingWall() ? -TouchingWall() : -player.lastWall;
      Jump(false);
      player.vel.x = away * WALL_JUMP_FORCE_X;
      player.vel.y = -WALL_JUMP_FORCE_Y;
      events.wallJump = true;
      events.wallPos = (Vector2){player.box.x + (away > 0 ? 0 : PLAYER_W),
                                 player.box.y + PLAYER_H / 2};
      events.wallDirection = away;
      player.wallJumping = true;
      player.wallJumpTime = WALL_JUMP_TIME;
      if (DO_TURN_ON_WALL_JUMP)
        player.facingRight = away > 0;
      player.wallGrace = 0;
    } else if (player.airJumps > 0 && !player.overheated &&
               (ALLOW_JUMP_WHILE_RISING || player.vel.y >= 0)) {
      player.airJumps--;
      // grab the position before Jump() moves us
      events.airJump = true;
      events.airJumpPos = Feet();
      Jump(false);
      AddHeat(HEAT_DOUBLE);
    }
  }
  // jump cut is extra gravity, not zeroing velocity
  if (!input.jumpHeld && player.vel.y < 0 && !player.jumpCut &&
      !player.burstRising)
    player.jumpCut = true;
}

static void UpdateRunning(float dt) {
  if (player.wallJumpTime > 0)
    player.wallJumpTime = fmaxf(0, player.wallJumpTime - dt);
  if (player.wallJumpTime <= 0)
    player.wallJumping = false;
  if (player.wallJumping && player.wallJumpTime > 0) {
    // ease steering in so the push-off isn't cancelled right away
    float target = input.moveDir * RUN_MAX_SPEED;
    target = player.vel.x + (target - player.vel.x) * WALL_JUMP_RUN_LERP;
    player.vel.x +=
        (target - player.vel.x) * Clamp(RUN_ACCEL * ACCEL_IN_AIR * dt, 0, 1);
  } else {
    float target = input.moveDir * RUN_MAX_SPEED;
    float rate = player.grounded ? (input.moveDir ? RUN_ACCEL : RUN_DECEL)
                                 : (input.moveDir ? RUN_ACCEL * ACCEL_IN_AIR
                                                  : RUN_DECEL * DECEL_IN_AIR);
    // more control at the apex
    if (!player.grounded && fabsf(player.vel.y) < HANG_THRESHOLD &&
        !player.burstRising) {
      rate *= HANG_ACCEL_MULT;
      target *= HANG_SPEED_MULT;
    }
    // don't brake burst speed while steering the same way
    if (CONSERVE_MOMENTUM && !player.grounded && input.moveDir &&
        player.vel.x * input.moveDir > 0 && fabsf(player.vel.x) > fabsf(target))
      rate = 0;
    player.vel.x += (target - player.vel.x) * Clamp(rate * dt, 0, 1);
  }
  // the exponential approach never quite arrives, so snap
  if (!input.moveDir && fabsf(player.vel.x) < SNAP_MIN)
    player.vel.x = 0;
  if (input.moveDir && player.vel.x * input.moveDir > 0 &&
      fabsf(fabsf(player.vel.x) - RUN_MAX_SPEED) < SNAP_MAX &&
      (fabsf(player.vel.x) < RUN_MAX_SPEED || player.grounded))
    player.vel.x = input.moveDir * RUN_MAX_SPEED;
}

static void UpdateBurstCharge(float dt) {
  if (input.burstHeld && !player.overheated) {
    player.charging = true;
    player.charge = fminf(BURST_CHARGE_TIME, player.charge + dt);
  }
  // letting go early just wastes the charge
  if (!input.burstHeld && player.charging) {
    if (player.charge >= BURST_CHARGE_TIME)
      Burst();
    player.charge = 0;
    player.charging = false;
  }
}

static void ApplyGravity(float dt) {
  float gravityMult = 1.0f;
  float maxFall = MAX_FALL_SPEED;
  // first match wins
  if (player.burstRising && player.vel.y < 0)
    gravityMult = BOMB_BURST_RISE_GRAVITY;
  else {
    if (player.burstRising && player.vel.y >= 0)
      player.burstRising = false;
    if (input.fastFall && player.vel.y > 0) {
      gravityMult = FAST_FALL_MULT;
      maxFall = MAX_FAST_FALL;
    } else if (player.jumpCut && player.vel.y < 0)
      gravityMult = JUMP_CUT_GRAV_MULT;
    else if (!player.grounded && fabsf(player.vel.y) < HANG_THRESHOLD)
      gravityMult = HANG_GRAV_MULT;
    else if (player.vel.y > 0)
      gravityMult = FALL_GRAV_MULT;
  }
  // only the fall speed is capped
  player.vel.y = fminf(player.vel.y + GRAVITY * gravityMult * dt, maxFall);
  if (player.vel.y > 0)
    player.jumpFalling = true;
}

static void MovePlayer(float dt) {
  // rebuilt every step: MoveAxis sets it on a downward hit, the probe below
  // covers standing still
  player.grounded = false;
  MoveAxis(player.vel.x * dt, true);
  MoveAxis(player.vel.y * dt, false);
  Rectangle feet = player.box;
  feet.y += 2;
  if (player.vel.y >= 0 && Solid(feet)) {
    player.grounded = true;
    player.airJumps = AIR_JUMPS;
    player.jumpCut = false;
    player.jumpFalling = false;
    player.burstRising = false;
    player.wallJumping = false;
  }
}

void Player_Update(float dt) {
  // order matters here, don't shuffle
  ReadInput();
  CountDownTimers(dt);
  HandleJumpButton();
  UpdateRunning(dt);
  UpdateBurstCharge(dt);
  ApplyGravity(dt);
  MovePlayer(dt);
}
