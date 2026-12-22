#include "audio.h"
#include "game.h"
#include "menus.h"
#include "raylib.h"

static int menuChoice;

// Draws the title + items, handles input, returns the chosen index or -1.
// Input lives in here so it has to be called exactly once per frame.
// TODO hard-coded 1280 layout, fine until the window size is configurable
static int DrawMenu(const char *title, const char *items[], int count, int y) {
  int choice = menuChoice;
  UI_Text(title, (1280 - UI_Measure(title, 44)) / 2, 100, 44, WHITE);
  if (!count)
    return -1;
  // list can shrink (last level page)
  if (choice >= count)
    choice = count - 1;
  // keys are ignored mid-transition so they can't act on a screen that's
  // about to change
  if (!Transition_Active() && IsKeyPressed(KEY_UP))
    choice = (choice + count - 1) % count;
  if (!Transition_Active() && IsKeyPressed(KEY_DOWN))
    choice = (choice + 1) % count;
  if (choice != menuChoice)
    SoundPlay(SFX_SELECT);
  for (int i = 0; i < count; i++) {
    DrawRectangle(500, y + i * 52, 280, 42, i == choice ? DARKBLUE : DARKGRAY);
    UI_Text(items[i], (1280 - UI_Measure(items[i], 22)) / 2, y + i * 52 + 10,
            22, WHITE);
  }
  menuChoice = choice;
  if (Transition_Active() || !IsKeyPressed(KEY_ENTER))
    return -1;
  SoundPlay(SFX_CONFIRM);
  return choice;
}

static void DrawMainMenu(void) {
  const char *items[] = {"Play", "Level Select", "Quit"};
  switch (DrawMenu("OVERHEAT", items, 3, 300)) {
  case 0:
    StartLevel(0);
    break;
  case 1:
    levelPage = 0;
    menu = MENU_LEVELS;
    break;
  case 2:
    quitRequested = true;
    break;
  }
}

static void DrawLevelMenu(void) {
  // 6 levels per page
  if (!Transition_Active() && IsKeyPressed(KEY_LEFT) && levelPage > 0) {
    levelPage--;
    menuChoice = 0;
    SoundPlay(SFX_SELECT);
  }
  if (!Transition_Active() && IsKeyPressed(KEY_RIGHT) &&
      (levelPage + 1) * 6 < levelCount) {
    levelPage++;
    menuChoice = 0;
    SoundPlay(SFX_SELECT);
  }
  int first = levelPage * 6, count = MIN(6, levelCount - first);
  const char *items[6];
  for (int i = 0; i < count; i++)
    items[i] = levelNames[first + i];
  int choice = DrawMenu("SELECT LEVEL", items, count, 220);
  // choice is relative to the page
  if (choice >= 0)
    StartLevel(first + choice);
  if (!count)
    UI_Text("No levels found", 530, 220, 24, WHITE);
  UI_Text(TextFormat("Page %d / %d  |  Left / Right  |  Esc back",
                     levelPage + 1, MAX(1, (levelCount + 5) / 6)),
          420, 600, 20, WHITE);
}

static void DrawFinishMenu(void) {
  DrawRectangle(0, 0, 1280, 720, (Color){0, 0, 0, 195});
  UI_Text(TextFormat("Crystals: %d / %d", player.collected, level.crystalCount),
          530, 195, 26, ORANGE);
  UI_Text(TextFormat("Time: %.2f seconds", runTime), 530, 235, 26, WHITE);
  bool next = selectedLevel + 1 < levelCount;
  // last level only shows the first two, hence the count below
  const char *items[] = {"Restart", next ? "Next Level" : "Level Select",
                         "Level Select"};
  if (!next)
    UI_Text("All levels complete!", 530, 275, 20, GREEN);
  int choice = DrawMenu("LEVEL COMPLETE!", items, next ? 3 : 2, 330);
  if (choice == 0)
    StartLevel(selectedLevel);
  if (choice == 1 && next)
    StartLevel(selectedLevel + 1);
  // Level Select is index 2, or 1 on the last level
  if (choice == 2 || (choice == 1 && !next)) {
    levelPage = 0;
    menu = MENU_LEVELS;
  }
}

static void DrawPauseMenu(void) {
  DrawRectangle(0, 0, 1280, 720, (Color){0, 0, 0, 185});
  const char *items[] = {"Resume", "Restart", "Level Select", "Main Menu",
                         "Settings"};
  switch (DrawMenu("PAUSED", items, 5, 280)) {
  case 0:
    menu = MENU_PLAY;
    break;
  case 1:
    StartLevel(selectedLevel);
    break;
  case 2:
    levelPage = 0;
    menu = MENU_LEVELS;
    break;
  case 3:
    menu = MENU_MAIN;
    break;
  case 4:
    menu = MENU_SETTINGS;
    break;
  }
}

// Esc also goes back, that's handled in main.c
static void DrawSettingsMenu(void) {
  DrawRectangle(0, 0, 1280, 720, (Color){0, 0, 0, 185});
  // labels show the current state so this is rebuilt each frame
  const char *items[] = {soundEnabled ? "Sound: ON" : "Sound: OFF",
                         musicEnabled ? "Music: ON" : "Music: OFF",
                         IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)
                             ? "Fullscreen: ON"
                             : "Fullscreen: OFF",
                         "Back"};
  switch (DrawMenu("SETTINGS", items, 4, 280)) {
  case 0:
    SoundToggle();
    break;
  case 1:
    MusicToggle();
    break;
  case 2:
    RequestFullscreenToggle(); // main.c applies it next frame
    break;
  case 3:
    menu = MENU_PAUSE;
    break;
  }
}

void Menus_Reset(void) { menuChoice = 0; }
void Menus_Draw(void) {
  if (menu == MENU_MAIN)
    DrawMainMenu();
  else if (menu == MENU_LEVELS)
    DrawLevelMenu();
  else if (menu == MENU_PAUSE)
    DrawPauseMenu();
  else if (menu == MENU_SETTINGS)
    DrawSettingsMenu();
  else if (menu == MENU_FINISH)
    DrawFinishMenu();
}
