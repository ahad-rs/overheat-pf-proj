// Reads the ASCII maps  (# . P * E). level.c uses
// them for collision, spawn, crystals, finish and auto-tiling.
#ifndef LEVEL_H
#define LEVEL_H

#include "raylib.h"
#include <stdbool.h>

#define LEVEL_MAX_CRYSTALS 3
#define LEVEL_TILE_SIZE 32
#define MAX_GRID 2048
#define MAX_LEVELS 64

typedef struct {
  Rectangle crystals[LEVEL_MAX_CRYSTALS];
  bool crystalTaken[LEVEL_MAX_CRYSTALS];
  int crystalCount;
  bool hasStart;
  bool hasEnd;
  Vector2 start;       // bottom-center of the PlayerStart
  float width, height; // world pixels, not characters

  // 2048 x 2048 = 4 MB. Don't put a Level on the stack or copy it by value.
  char cells[MAX_GRID][MAX_GRID];
  int columns, rows;
} Level;

// reads levels/levels.txt, fills names[], returns the count
int Level_List(char names[][64]);
bool Level_Load(Level *level, int index);
void Level_Unload(Level *level);
void Level_UnloadArt(void); // after Level_Unload, at shutdown
// only draws what's inside `view`
void Level_Draw(const Level *level, Rectangle view);
bool Level_TouchesTile(const Level *level, Rectangle player, char tile);
bool Level_TouchesFinish(const Level *level, Rectangle player);
// returns how many were newly taken
int Level_CollectCrystals(Level *level, Rectangle player);
void Level_UpdateCrystals(void);
#endif
