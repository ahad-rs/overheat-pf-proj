#ifndef GAME_H
#define GAME_H
#include "level.h"
#include "player.h"
#include "water.h"
#include <stdbool.h>
// args get evaluated twice, no MIN(i++, j)
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

typedef enum {
  MENU_MAIN,
  MENU_LEVELS,
  MENU_PLAY,
  MENU_PAUSE,
  MENU_SETTINGS,
  MENU_FINISH
} Menu;

// Set by player/level code during a physics step, turned into sounds and dust
// by ProcessEvents.
typedef struct {
  // airJump = the heat-powered double jump
  bool jump, groundJump, airJump, wallJump, burst, land, crystal, death;
  Vector2 jumpPos, airJumpPos, wallPos, burstPos, landPos;
  int wallDirection; // -1 pushed left, +1 pushed right
} GameEvents;

// defined in main.c (`level` lives in level.c)
extern GameEvents events;
extern Menu menu;
extern int selectedLevel, levelCount, levelPage;
extern char levelNames[MAX_LEVELS][64];
extern bool debug, quitRequested;
extern float runTime;
extern Level level;

void ReloadLevel(void);
void RequestFullscreenToggle(void);
// Wipes to the level and loads it once the screen is covered. Ignored during a
// transition or for a bad index.
void StartLevel(int index);
void ProcessEvents(void);
// true from death until the next level loads, player isn't drawn meanwhile
extern bool playerDead;
// death hold or wipe running, input is ignored
bool Transition_Active(void);
void PlayerDied(void);

// shared UI font (render.c), use these instead of DrawText/MeasureText
void UI_Load(void);
void UI_Unload(void);
void UI_Text(const char *text, int x, int y, int size, Color color);
int UI_Measure(const char *text, int size);
// progress 0..1, opening = false covers the screen, true uncovers it
void Render_Wipe(float progress, bool opening);
#endif
