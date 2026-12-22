// dust puffs, speed rings, death burst
#include "fx.h"
#include <math.h>
#include <stddef.h>

#define MAX_RINGS 16
#define MAX_DUST 128
// defaults for any DustBurst field left at 0
#define DUST_COUNT 6
#define DUST_SIZE_MIN 24.0f
#define DUST_SIZE_MAX 48.0f
#define DUST_LIFE_MIN 0.25f
#define DUST_LIFE_MAX 0.50f
#define DUST_DRAG 4.0f
#define DUST_TINT ((Color){36, 15, 36, 255})

// also the length of the fade-out
#define RING_LIFE 0.4f
typedef struct {
  Vector2 pos;
  float angle, age;
} Ring;
static Ring rings[MAX_RINGS];

// a slot is free when age >= life. heightScale < 1 squashes the puff flat
typedef struct {
  Vector2 pos, vel;
  float age, life, startSize, heightScale;
} Dust;
static Dust dust[MAX_DUST];

#define DEATH_COUNT 10
#define DEATH_LIFE 0.48f
#define DEATH_SPEED 420.0f
#define DEATH_DIAMETER 28.0f
// own state instead of the dust pool, so the ring stays perfect when the pool
// is full
static Vector2 deathCenter;
static float deathAge = DEATH_LIFE; // starts "finished"

void Fx_Death(Vector2 center) {
  deathCenter = center;
  deathAge = 0;
}
static Texture2D ringTexture;
static float cooldown;

static float RandomRange(float lo, float hi) {
  return lo + (hi - lo) * (float)GetRandomValue(0, 10000) / 10000.0f;
}
void Fx_Load(void) {
  // optional, no texture just means no rings
  if (FileExists("fx/speedring.png")) {
    ringTexture = LoadTexture("fx/speedring.png");
    if (ringTexture.id)
      SetTextureFilter(ringTexture, TEXTURE_FILTER_POINT);
  }
}
void Fx_Unload(void) {
  if (ringTexture.id)
    UnloadTexture(ringTexture);
}
void Fx_Reset(void) {
  deathAge = DEATH_LIFE;
  // life = 0 and age = 0 counts as free
  for (int i = 0; i < MAX_DUST; i++)
    dust[i].life = 0;
  for (int i = 0; i < MAX_RINGS; i++)
    rings[i].age = RING_LIFE;
  cooldown = 0;
}
void Fx_Dust(DustBurst b) {
  int count = b.count > 0 ? b.count : DUST_COUNT;
  float sizeMin = b.sizeMin > 0 ? b.sizeMin : DUST_SIZE_MIN;
  float sizeMax = b.sizeMax > 0 ? b.sizeMax : DUST_SIZE_MAX;
  float lifeMin = b.lifeMin > 0 ? b.lifeMin : DUST_LIFE_MIN;
  float lifeMax = b.lifeMax > 0 ? b.lifeMax : DUST_LIFE_MAX;

  for (int n = 0; n < count; n++) {
    Dust *d = NULL;
    for (int i = 0; i < MAX_DUST && !d; i++)
      if (dust[i].age >= dust[i].life)
        d = &dust[i];
    if (!d)
      return; // pool full, drop the rest
    d->pos = (Vector2){b.center.x + RandomRange(-b.spread.x, b.spread.x),
                       b.center.y + RandomRange(-b.spread.y, b.spread.y)};
    d->vel = (Vector2){b.drift.x + RandomRange(-b.jitter.x, b.jitter.x),
                       b.drift.y + RandomRange(-b.jitter.y, b.jitter.y)};
    d->startSize = RandomRange(sizeMin, sizeMax);
    d->life = RandomRange(lifeMin, lifeMax);
    d->heightScale = b.heightScale > 0 ? b.heightScale : 1.0f;
    d->age = 0;
  }
}
void Fx_Tick(float dt, Vector2 pos, Vector2 vel) {
  deathAge = fminf(DEATH_LIFE, deathAge + dt);
  for (int i = 0; i < MAX_DUST; i++) {
    Dust *d = &dust[i];
    if (d->age >= d->life)
      continue;
    d->age += dt;
    if (d->age >= d->life)
      continue;
    d->pos.x += d->vel.x * dt;
    d->pos.y += d->vel.y * dt;
    // drag, clamped so a big dt can't flip the velocity
    float keep = fmaxf(0, 1.0f - DUST_DRAG * dt);
    d->vel.x *= keep;
    d->vel.y *= keep;
  }
  if (cooldown > 0)
    cooldown -= dt;
  // Age the rings and reuse the first expired slot for a new one when we're
  // going faster than 950 px/s. The cooldown limits it to one per 0.12s even
  // though the check sits inside the loop.
  for (int i = 0; i < MAX_RINGS; i++) {
    if (rings[i].age < RING_LIFE)
      rings[i].age += dt;
    if (rings[i].age >= RING_LIFE && cooldown <= 0 &&
        (fabsf(vel.x) > 950 || fabsf(vel.y) > 950)) {
      rings[i] = (Ring){pos, atan2f(vel.y, vel.x) * RAD2DEG, 0};
      cooldown = 0.12f;
    }
  }
}
void Fx_Draw(void) {
  if (deathAge < DEATH_LIFE) {
    float t = deathAge / DEATH_LIFE;
    float distance = DEATH_SPEED * deathAge;
    float radius = DEATH_DIAMETER * 0.5f * (1 - t);
    for (int i = 0; i < DEATH_COUNT; i++) {
      float angle = 2.0f * PI * i / DEATH_COUNT;
      Vector2 pos = {deathCenter.x + cosf(angle) * distance,
                     deathCenter.y + sinf(angle) * distance};
      DrawCircleV(pos, radius, DUST_TINT);
    }
  }
  for (int i = 0; i < MAX_DUST; i++) {
    Dust *d = &dust[i];
    if (d->age >= d->life)
      continue;
    // (1 - t)^2: shrinks fast, then lingers as a small puff
    float t = d->age / d->life;
    float size = d->startSize * (1 - t) * (1 - t);
    // DrawEllipse takes ints, so flat puffs snap to whole pixels
    if (d->heightScale == 1.0f)
      DrawCircleV(d->pos, size / 2, DUST_TINT);
    else
      DrawEllipse((int)d->pos.x, (int)d->pos.y, size / 2,
                  size / 2 * d->heightScale, DUST_TINT);
  }
  for (int i = 0; i < MAX_RINGS; i++)
    if (rings[i].age < RING_LIFE) {
      Ring *r = &rings[i];
      float fade = 1 - r->age / RING_LIFE;
      if (ringTexture.id) {
        float scale = 1.0f + (r->age * 2.0f);
        float w = ringTexture.width * 1.5f * scale;
        float h = ringTexture.height * 1.5f * scale;
        DrawTexturePro(ringTexture,
                       (Rectangle){0, 0, (float)ringTexture.width,
                                   (float)ringTexture.height},
                       (Rectangle){r->pos.x, r->pos.y, w, h},
                       (Vector2){w / 2, h / 2}, r->angle,
                       (Color){200, 240, 255, (unsigned char)(255 * fade)});
      }
    }
}
