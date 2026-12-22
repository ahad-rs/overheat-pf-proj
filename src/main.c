// Overheat
#include "audio.h"
#include "fx.h"
#include "game.h"
#include "menus.h"
#include "render.h"
#include "resource_dir.h"
#include <math.h>

// fixed 240 Hz physics, frame rate doesn't matter
#define PHYSICS_DT (1.0f / 240.0f)
Color backgroundcolor = {145, 28, 71, 255};
GameEvents events;
Menu menu = MENU_MAIN;
int selectedLevel, levelCount, levelPage;
char levelNames[MAX_LEVELS][64];
bool debug, quitRequested;
float runTime;
// frame time not yet simulated
//
static float accumulator;
// applied at the top of the next frame so the window mode never changes
// mid-draw
static bool fullscreenRequested;
void RequestFullscreenToggle(void) { fullscreenRequested = true; }

// only call while the wipe has the screen covered, or the level pops in
static void LoadLevelNow(void) {
  if (!Level_Load(&level, selectedLevel))
    TraceLog(LOG_WARNING, "Could not load level %d", selectedLevel);
  playerDead = false;
  // order matters: Player_Reset reads level.start, Water_Reset reads the player
  Player_Reset();
  Water_Reset();
  Fx_Reset();
  events = (GameEvents){0};
  runTime = 0;
  accumulator = 0;
}

// Every level start, restart, death and finish goes through one wipe state
// machine: IDLE -> (DEATH hold ->) CLOSE -> OPEN -> IDLE
#define WIPE_SECONDS 0.30f
#define FINISH_WIPE_SECONDS 0.15f
#define DEATH_HOLD 0.48f
typedef enum { WIPE_IDLE, WIPE_DEATH, WIPE_CLOSE, WIPE_OPEN } WipePhase;
static WipePhase wipe;
static float wipeTime;
static int pendingLevel;
// the current CLOSE leads to the finish screen, not a level load
static bool finishWipe;
static float wipeSeconds = WIPE_SECONDS;
bool playerDead;

bool Transition_Active(void) { return wipe != WIPE_IDLE; }

void StartLevel(int index) {
  if (Transition_Active() || index < 0 || index >= levelCount)
    return;
  // selectedLevel changes once the screen is covered, so the old level stays
  // visible while the wipe closes
  pendingLevel = index;
  finishWipe = false;
  wipeSeconds = WIPE_SECONDS;
  wipe = WIPE_CLOSE;
  wipeTime = 0;
  accumulator = 0;
}

void ReloadLevel(void) { StartLevel(selectedLevel); }

void PlayerDied(void) {
  if (Transition_Active())
    return;
  playerDead = true;
  // so the death sound plays right away
  events.death = true;
  ProcessEvents();
  Fx_Death((Vector2){player.box.x + player.box.width / 2,
                     player.box.y + player.box.height / 2});
  pendingLevel = selectedLevel;
  finishWipe = false;
  wipeSeconds = WIPE_SECONDS;
  wipe = WIPE_DEATH;
  wipeTime = 0;
  accumulator = 0;
}

static void StartFinish(void) {
  finishWipe = true;
  wipeSeconds = FINISH_WIPE_SECONDS;
  wipe = WIPE_CLOSE;
  wipeTime = 0;
  accumulator = 0;
  SoundPlay(SFX_FINISH);
}

static void UpdateTransition(float dt) {
  wipeTime += dt;
  if (wipe == WIPE_DEATH) {
    // zero pos/vel so Fx_Tick doesn't spawn speed rings
    Fx_Tick(dt, (Vector2){0, 0}, (Vector2){0, 0});
    if (wipeTime >= DEATH_HOLD) {
      wipe = WIPE_CLOSE;
      wipeTime = 0;
    }
  } else if (wipe == WIPE_CLOSE && wipeTime >= wipeSeconds) {
    // fully black, swap now
    if (finishWipe) {
      menu = MENU_FINISH;
    } else {
      selectedLevel = pendingLevel;
      LoadLevelNow();
      menu = MENU_PLAY;
    }
    wipe = WIPE_OPEN;
    // guarantees one fully black frame
    wipeTime = 0;
  } else if (wipe == WIPE_OPEN && wipeTime >= wipeSeconds) {
    wipe = WIPE_IDLE;
    wipeTime = 0;
    finishWipe = false;
  }
}

// dust amounts and positions are all hand tuned
void ProcessEvents(void) {
  if (events.groundJump)
    Fx_Dust((DustBurst){.center = events.jumpPos,
                        .spread = {20, 3},
                        .count = 6,
                        .drift = {0, -120},
                        .jitter = {90, 35}});
  // two flat puffs, one each way
  if (events.airJump) {
    for (int side = -1; side <= 1; side += 2)
      Fx_Dust((DustBurst){.center = events.airJumpPos,
                          .spread = {12, 2},
                          .count = 5,
                          .drift = {side * 230.0f, 0},
                          .jitter = {55, 12},
                          .sizeMin = 20,
                          .sizeMax = 36,
                          .heightScale = 0.45f});
  }
  if (events.jump)
    SoundPlay(SFX_JUMP);
  if (events.wallJump) {
    Fx_Dust((DustBurst){.center = events.wallPos,
                        .spread = {3, 20},
                        .count = 6,
                        .drift = {events.wallDirection * 120.0f, -50},
                        .jitter = {45, 90}});
    SoundPlay(SFX_WALL);
  }
  if (events.burst) {
    Fx_Dust((DustBurst){.center = events.burstPos,
                        .spread = {12, 12},
                        .count = 12,
                        .sizeMin = 20,
                        .sizeMax = 40,
                        .jitter = {220, 220}});
    SoundPlay(SFX_BURST);
  }
  if (events.land)
    Fx_Dust((DustBurst){.center = events.landPos,
                        .spread = {30, 4},
                        .count = 10,
                        .drift = {0, -200}});
  if (events.crystal)
    SoundPlay(SFX_CRYSTAL);
  if (events.death)
    SoundPlay(SFX_DEATH);
  events = (GameEvents){0};
}

static void Update(float dt) {
  Player_Update(dt);
  Level_UpdateCrystals();
  ProcessEvents();
  runTime += dt;
  if (Level_TouchesFinish(&level, player.box)) {
    StartFinish();
    return;
  }
  // if the water got us, a death transition is already running
  if (Water_Update(dt))
    return;
  Vector2 center = {player.box.x + PLAYER_W / 2, player.box.y + PLAYER_H / 2};
  Fx_Tick(dt, center, player.vel);
}

int main(void) {
  SetConfigFlags(FLAG_VSYNC_HINT);
  InitWindow(1280, 720, "Overheat");
  // needs the GL context, so after InitWindow
  if (!Render_InitCanvas()) {
    CloseWindow();
    return 1;
  }
  // Esc is pause/back, not quit
  SetExitKey(KEY_NULL);
  // before loading any asset, paths are relative to resources/
  SearchAndSetResourceDir("resources");
  SoundLoadAll();
  Fx_Load();
  UI_Load();
  levelCount = Level_List(levelNames);
  LoadLevelNow();
  while (!WindowShouldClose() && !quitRequested) {
    if (fullscreenRequested || IsKeyPressed(KEY_F11)) {
      ToggleBorderlessWindowed();
      fullscreenRequested = false;
    }
    Menu previousMenu = menu;
    // cap dt so a stall (window drag etc.) doesn't cause a physics pile-up
    float dt = fminf(GetFrameTime(), 0.05f);
    // input is ignored on any frame that started in a transition
    bool wasTransitioning = Transition_Active();
    if (wasTransitioning)
      UpdateTransition(dt);
    if (!wasTransitioning && IsKeyPressed(KEY_ESCAPE)) {
      if (menu == MENU_PLAY) {
        menu = MENU_PAUSE;
        SoundPlay(SFX_PAUSE);
      } else if (menu == MENU_PAUSE) {
        menu = MENU_PLAY;
        SoundPlay(SFX_PAUSE);
      } else if (menu == MENU_SETTINGS) {
        menu = MENU_PAUSE;
      } else if (menu == MENU_LEVELS)
        menu = MENU_MAIN;
    }
    if (!wasTransitioning && menu == MENU_PLAY) {
      if (IsKeyPressed(KEY_F1))
        debug = !debug;
      if (IsKeyPressed(KEY_R))
        ReloadLevel();
      // jump is sampled per frame and buffered until the next step.
      // the check matters: R above may have just started a transition
      if (!Transition_Active()) {
        Player_QueueJump();
        accumulator += dt;
      }
      // stop early if a step starts a transition (death/finish)
      while (!Transition_Active() && menu == MENU_PLAY &&
             accumulator >= PHYSICS_DT) {
        accumulator -= PHYSICS_DT;
        Update(PHYSICS_DT);
      }
      if (menu == MENU_PLAY && !Transition_Active())
        Render_Update(dt);
    }
    if (menu != previousMenu)
      Menus_Reset();
    previousMenu = menu;
    Render_BeginCanvas();
    ClearBackground(backgroundcolor);
    // main and level select have no world behind them
    if (menu != MENU_MAIN && menu != MENU_LEVELS)
      Render_Draw();
    Menus_Draw();
    if (wipe == WIPE_CLOSE || wipe == WIPE_OPEN)
      Render_Wipe(wipeTime / wipeSeconds, wipe == WIPE_OPEN);
    Render_EndCanvas();
    // music needs feeding every frame, menus and transitions included
    MusicUpdate(dt, menu == MENU_MAIN || menu == MENU_LEVELS,
                menu == MENU_PAUSE || menu == MENU_SETTINGS,
                finishWipe || menu == MENU_FINISH,
                menu == MENU_FINISH && !Transition_Active());
    // Menus_Draw can change menu too (picking Play etc.)
    if (menu != previousMenu)
      Menus_Reset();
  }
  // order matters: level before its art, sounds before the audio device,
  // canvas before the window
  Level_Unload(&level);
  Level_UnloadArt();
  Fx_Unload();
  UI_Unload();
  SoundUnloadAll();
  Render_UnloadCanvas();
  CloseWindow();
  return 0;
}
