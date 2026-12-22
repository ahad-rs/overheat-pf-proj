#include "art.h"
#include "fx.h"
#include "game.h"
#include "raylib.h"
#include "render.h"
#include <math.h>

// matches the window size in main.c
#define VIEW_W 1280.0f
#define VIEW_H 720.0f
Color watercolor = {109, 227, 227, 150};

static void DrawHud(int x, int y, int right, int bottom) {
  DrawRectangle(x + 20, y + 18, 220, 16, (Color){50, 50, 50, 255});
  DrawRectangle(x + 20, y + 18, (int)(220 * player.heat / 100), 16,
                player.overheated ? RED : ORANGE);
  UI_Text(TextFormat("HEAT %.0f%%", player.heat), x + 20, y + 37, 19, WHITE);
  // runTime only moves during physics steps, so this freezes on pause/finish
  UI_Text(TextFormat("TIME %d:%05.2f", (int)(runTime / 60.0f),
                     fmodf(runTime, 60.0f)),
          x + 20, y + 62, 22, WHITE);
  UI_Text(TextFormat("CRYSTALS %d/%d", player.collected, level.crystalCount),
          right - 155, y + 20, 21, ORANGE);
  if (level.crystalCount > 0 && player.collected == level.crystalCount)
    UI_Text("100% CRYSTALS", right - 195, y + 47, 18, GREEN);
  // y + 88 keeps the warning under the timer
  if (player.overheated)
    UI_Text("OVERHEATED - COOL DOWN", x + 20, y + 88, 20, RED);
  else if (player.charging)
    UI_Text(player.charge >= BURST_CHARGE_TIME ? "BURST READY" : "CHARGING...",
            right - 225, bottom - 25, 18, YELLOW);
  if (debug)
    UI_Text(TextFormat("speed:%.2f", fabsf(player.vel.x)), x + 20, y + 114, 16,
            YELLOW);
  UI_Text("A/D move | J jump | K burst | S fast fall | Esc pause", x + 20,
          bottom - 25, 16, GRAY);
}

void Render_Draw(void) {
  Camera2D camera = {0};
  // aim a bit above the feet to show more of what's overhead
  camera.target = (Vector2){player.box.x + player.box.width / 2,
                            player.box.y + player.box.height - 40};
  camera.offset = (Vector2){VIEW_W / 2, VIEW_H / 2};
  camera.zoom = 1;
  // world-space view rect, used to skip off-screen tiles
  Rectangle view = {camera.target.x - VIEW_W / 2, camera.target.y - VIEW_H / 2,
                    VIEW_W, VIEW_H};

  BeginMode2D(camera);
  Level_Draw(&level, view);
  // right edge sits at water.x, same strip Water_Update kills on
  DrawRectangleRec(
      (Rectangle){water.x - 80, view.y - 200, 80, view.height + 400},
      watercolor);
  Fx_Draw();
  if (!playerDead)
    Art_DrawPlayer(&(ArtPlayer){
        .box = player.box,
        .velocity = player.vel,
        .grounded = player.grounded,
        .facingRight = player.facingRight,
        .hot = player.overheated,
        .chargedFlash = player.charging && player.charge >= BURST_CHARGE_TIME &&
                        !player.overheated});
  // debug: solid tiles in green, hitbox in red
  if (debug) {
    for (int y = MAX(0, (int)floorf(view.y / LEVEL_TILE_SIZE));
         y <
         MIN(level.rows, (int)ceilf((view.y + view.height) / LEVEL_TILE_SIZE));
         y++)
      for (int x = MAX(0, (int)floorf(view.x / LEVEL_TILE_SIZE));
           x < MIN(level.columns,
                   (int)ceilf((view.x + view.width) / LEVEL_TILE_SIZE));
           x++)
        if (level.cells[y][x] == '#') {
          Rectangle tile = {x * LEVEL_TILE_SIZE, y * LEVEL_TILE_SIZE,
                            LEVEL_TILE_SIZE, LEVEL_TILE_SIZE};
          if (CheckCollisionRecs(tile, view))
            DrawRectangleLinesEx(tile, 2, GREEN);
        }
    if (!playerDead)
      DrawRectangleLinesEx(player.box, 2, RED);
  }
  EndMode2D();

  // HUD goes after EndMode2D or it scrolls with the camera
  DrawHud(0, 0, 1280, 720);
}
void Render_Update(float dt) {
  Art_UpdatePlayerAnim(player.grounded, player.vel.x, dt);
}

static Font uiFont;
static bool ownsFont; // the default font belongs to raylib, don't unload it
void UI_Load(void) {
  uiFont = GetFontDefault();
  if (FileExists("fonts/ui.ttf")) {
    // rasterised big and scaled down so it stays sharp at every UI size
    Font loaded = LoadFontEx("fonts/ui.ttf", 64, NULL, 0);
    if (loaded.texture.id && loaded.texture.id != uiFont.texture.id) {
      uiFont = loaded;
      ownsFont = true;
      SetTextureFilter(uiFont.texture, TEXTURE_FILTER_BILINEAR);
    }
  } else
    TraceLog(LOG_WARNING, "Missing fonts/ui.ttf; using default UI font");
}
void UI_Unload(void) {
  if (ownsFont)
    UnloadFont(uiFont);
  ownsFont = false;
}
// (x, y) is top-left
void UI_Text(const char *text, int x, int y, int size, Color color) {
  DrawTextEx(uiFont, text, (Vector2){x, y}, (float)size, 1.0f, color);
}
// use this instead of MeasureText so it matches UI_Text
int UI_Measure(const char *text, int size) {
  return (int)MeasureTextEx(uiFont, text, (float)size, 1.0f).x;
}

// Slanted black wipe. Closing grows from the left, opening shrinks off to the
// right. progress is 0..1.
void Render_Wipe(float progress, bool opening) {
  float w = VIEW_W, h = VIEW_H, slant = h * 0.42f;
  // starts `slant` off-screen so the angled edge is hidden at 0 and fully gone
  // at 1
  float edge = -slant + (w + slant) * progress;
  Vector2 a, b, c, d;
  if (!opening) {
    a = (Vector2){-slant, 0};
    b = (Vector2){-slant, h};
    c = (Vector2){edge + slant, h};
    d = (Vector2){edge, 0};
  } else {
    a = (Vector2){edge, 0};
    b = (Vector2){edge + slant, h};
    c = (Vector2){w + slant, h};
    d = (Vector2){w + slant, 0};
  }
  DrawTriangle(a, b, c, BLACK);
  DrawTriangle(a, c, d, BLACK);
}

// everything draws into a 1280x720 canvas, even in fullscreen
static RenderTexture2D canvas;
bool Render_InitCanvas(void) {
  canvas = LoadRenderTexture((int)VIEW_W, (int)VIEW_H);
  if (!canvas.id) {
    TraceLog(LOG_ERROR, "Could not create virtual screen");
    return false;
  }
  SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);
  return true;
}
void Render_BeginCanvas(void) { BeginTextureMode(canvas); }
void Render_EndCanvas(void) {
  EndTextureMode();
  // fit to the window, leftover space becomes black bars
  float sw = GetScreenWidth(), sh = GetScreenHeight();
  float scale = fminf(sw / VIEW_W, sh / VIEW_H);
  float w = VIEW_W * scale, h = VIEW_H * scale;
  BeginDrawing();
  ClearBackground(BLACK);
  // negative height because render textures are upside down
  DrawTexturePro(canvas.texture, (Rectangle){0, 0, VIEW_W, -VIEW_H},
                 (Rectangle){(sw - w) / 2, (sh - h) / 2, w, h}, (Vector2){0, 0},
                 0, WHITE);
  EndDrawing();
}
void Render_UnloadCanvas(void) { UnloadRenderTexture(canvas); }
