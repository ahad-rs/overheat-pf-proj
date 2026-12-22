// the player is one rounded Rectangle, tinted and transformed when drawn
#include "art.h"
#include "player.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>

// shapes are authored in a 64x64 box and scaled to the player
#define PLAYER_IMAGE_SIZE 64
#define IDLE_CYCLE_SECONDS 1
#define IDLE_SQUASH 0.025f
#define IDLE_BLEND_SPEED 5.0f

#define BODY_INSET 4.0f
#define BODY_SIZE 56.0f
#define BODY_ROUNDNESS 0.1f
#define BODY_ROUND_SEGMENTS 8
// x, y, w, h. the right eye pokes 4 px past the body edge
static const Rectangle eyes[] = {{25, 18, 15, 12}, {48, 18, 16, 12}};
// multiplied by the body color, so the eyes darken with it
static Color eyecolor = {37, 23, 75, 255};
static Color base_color = {245, 169, 121, 255};
static Color hot_color = {245, 49, 39, 255};
// only ever one player, so this lives at file scope
static bool wasGrounded = true;
static float landingTime;
static float idlePhase; // 0..1
static float idleBlend; // 0..1

void Art_UpdatePlayerAnim(bool grounded, float vx, float dt) {
  if (!wasGrounded && grounded)
    landingTime = 0.14f;
  wasGrounded = grounded;
  bool idle = grounded && fabsf(vx) <= 30;
  landingTime = fmaxf(0, landingTime - dt);

  // ease the breathing in and out
  float target = idle ? 1.0f : 0.0f;
  float step = IDLE_BLEND_SPEED * fmaxf(dt, 0.0f);
  if (idleBlend < target)
    idleBlend = fminf(target, idleBlend + step);
  else
    idleBlend = fmaxf(target, idleBlend - step);

  // phase only moves while idle, so breathing resumes instead of snapping
  if (idle)
    idlePhase = fmodf(idlePhase + dt / IDLE_CYCLE_SECONDS, 1.0f);
}

void Art_DrawPlayer(const ArtPlayer *p) {
  float sx = 1.0f, sy = 1.0f;
  // squash and stretch opposite ways so the volume looks constant
  if (p->grounded && idleBlend > 0.0f) {
    float breathe = sinf(idlePhase * 2.0f * PI);
    float squash = IDLE_SQUASH * idleBlend * breathe;
    sx = 1.0f + squash;
    sy = 1.0f - squash;
  }
  if (!p->grounded) {
    // dead zone keeps the jump apex un-stretched
    if (p->velocity.y < -60) {
      sx = 0.84f;
      sy = 1.16f;
    } else if (p->velocity.y > 60) {
      sx = 0.93f;
      sy = 1.07f;
    }
  }
  // landing squash wins over everything else
  if (landingTime > 0) {
    float amount = landingTime / 0.14f;
    sx = 1.0f + 0.2f * amount;
    sy = 1.0f - 0.2f * amount;
  }

  // 640 = RUN_MAX_SPEED in player.c, max tilt 12 degrees
  float tilt = Clamp(p->velocity.x / 640.0f, -1, 1) * 12.0f;
  float width = PLAYER_W * sx;
  float height = PLAYER_H * sy;
  float cx = p->box.x + p->box.width / 2;
  // anchored at the feet so squashing doesn't lift or sink them
  float cy = p->box.y + p->box.height - height / 2;
  // the body stops BODY_INSET short of the art box, so push it down to the feet
  cy += BODY_INSET * height / PLAYER_IMAGE_SIZE;
  // 12 Hz flash when a burst is ready
  bool flash = p->chargedFlash && ((int)(GetTime() * 12.0) % 2 == 0);
  Color color = p->hot ? hot_color : flash ? hot_color : base_color;

  rlPushMatrix();
  rlTranslatef(cx, cy, 0);
  rlRotatef(tilt, 0, 0, 1);
  rlScalef(width / PLAYER_IMAGE_SIZE, height / PLAYER_IMAGE_SIZE, 1);
  rlTranslatef(-PLAYER_IMAGE_SIZE / 2.0f, -PLAYER_IMAGE_SIZE / 2.0f, 0);
  DrawRectangleRounded(
      (Rectangle){BODY_INSET, BODY_INSET, BODY_SIZE, BODY_SIZE}, BODY_ROUNDNESS,
      BODY_ROUND_SEGMENTS, color);
  for (int i = 0; i < 2; i++) {
    Rectangle eye = eyes[i];
    if (!p->facingRight)
      eye.x = PLAYER_IMAGE_SIZE - eye.x - eye.width;
    DrawRectangleRec(eye, (Color){eyecolor.r * color.r / 255,
                                  eyecolor.g * color.g / 255,
                                  eyecolor.b * color.b / 255, 255});
  }
  rlPopMatrix();
}
