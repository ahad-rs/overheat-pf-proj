// ASCII level reader + automatic ground tiles. The maps come from the ldtk2txt
// tool: # solid, . empty, P spawn, * crystal, E finish.
#include "game.h"
#include "level.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

Level level;
#define COOL_CRYSTAL 36.0f

// Drop ground PNGs in resources/tiles/. Each type tries <name>1..8.png and
// then <name>.png. Same order as groundNames[] below.
typedef enum {
  GROUND_TOP,
  GROUND_MID,
  GROUND_BOTTOM,
  GROUND_LEFT,
  GROUND_RIGHT,
  GROUND_TOP_LEFT,
  GROUND_TOP_RIGHT,
  GROUND_BOTTOM_LEFT,
  GROUND_BOTTOM_RIGHT,
  GROUND_TOWER_TOP,
  GROUND_TOWER_MID,
  GROUND_TOWER_BOTTOM,
  GROUND_PLATFORM,
  GROUND_PLATFORM_RIGHT,
  GROUND_PLATFORM_LEFT,
  GROUND_SINGLE,
  GROUND_INNER_ALL,
  GROUND_INNER_TOP_RIGHT,
  GROUND_INNER_TOP_LEFT,
  GROUND_INNER_BOTTOM_RIGHT,
  GROUND_INNER_BOTTOM_LEFT,
  GROUND_TWR_BETWEEN_UP,
  GROUND_TWR_BETWEEN_RIGHT,
  GROUND_TWR_BETWEEN_LEFT,
  GROUND_TWR_BETWEEN_DOWN,
  GROUND_TWR_ON_PLATFORM,
  GROUND_COUNT
} GroundType;

static const char *groundNames[GROUND_COUNT] = {
    "gndtop",
    "gndmid",
    "gndbottom",
    "gndleft",
    "gndright",
    "gndtopleft",
    "gndtopright",
    "gndbottomleft",
    "gndbottomright",
    "gndtowertop",
    "gndtowermid",
    "gndtowerbottom",
    "gndplatform",
    "gndplatformright",
    "gndplatformleft",
    "gndsingle",
    "gndinnerall",
    "gndinnertopright",
    "gndinnertopleft",
    "gndinnerbottomright",
    "gndinnerbottomleft",
    "gndtwrbtwnup",
    "gndtwrbtwnright",
    "gndtwrbtwnleft",
    "gndtwrbtwndown",
    "gndtwronplatform",
};

static Texture2D groundArt[GROUND_COUNT], crystalArt, finishArt;
static bool artLoaded;
static char levelFiles[MAX_LEVELS][256];
static int indexCount;

// empty texture (id == 0) if the file is missing
static Texture2D LoadTile(const char *path, int filter) {
  Texture2D tex = {0};
  if (FileExists(path)) {
    tex = LoadTexture(path);
    if (tex.id)
      SetTextureFilter(tex, filter);
  }
  return tex;
}

static void LoadGroundArt(void) {
  // loaded once, shared by every level
  if (artLoaded)
    return;
  artLoaded = true;
  for (int i = 0; i < GROUND_COUNT; i++) {
    char path[160];
    for (int n = 1; n <= 8 && !groundArt[i].id; n++) {
      snprintf(path, sizeof path, "tiles/%s%d.png", groundNames[i], n);
      groundArt[i] = LoadTile(path, TEXTURE_FILTER_POINT);
    }
    if (!groundArt[i].id) {
      snprintf(path, sizeof path, "tiles/%s.png", groundNames[i]);
      groundArt[i] = LoadTile(path, TEXTURE_FILTER_POINT);
    }
    // not fatal, those cells just draw nothing
    if (!groundArt[i].id)
      TraceLog(LOG_WARNING, "Missing ground tile: %s", groundNames[i]);
  }
  crystalArt = LoadTile("tiles/crystal.png", TEXTURE_FILTER_BILINEAR);
  finishArt = LoadTile("tiles/finishline.png", TEXTURE_FILTER_POINT);
}

static void UnloadGroundArt(void) {
  for (int i = 0; i < GROUND_COUNT; i++)
    if (groundArt[i].id)
      UnloadTexture(groundArt[i]);
  if (crystalArt.id)
    UnloadTexture(crystalArt);
  if (finishArt.id)
    UnloadTexture(finishArt);
  artLoaded = false;
}

// Outside the map counts as empty, so there are no invisible boundary walls.
// The player can walk off the sides; only falling below is handled
// (Water_Update).
static bool IsWall(const Level *level, int x, int y) {
  if (x < 0 || x >= level->columns || y < 0 || y >= level->rows)
    return false;
  return level->cells[y][x] == '#';
}

// One-wide columns get tower art, everything else goes by exposed edges and
// corners. New terrain sprites probably need a new rule in here.
static GroundType ChooseGround(const Level *level, int x, int y) {
  bool up = IsWall(level, x, y - 1);
  bool down = IsWall(level, x, y + 1);
  bool left = IsWall(level, x - 1, y);
  bool right = IsWall(level, x + 1, y);

  bool topRight = IsWall(level, x + 1, y - 1);
  bool topLeft = IsWall(level, x - 1, y - 1);
  bool bottomRight = IsWall(level, x + 1, y + 1);
  bool bottomLeft = IsWall(level, x - 1, y + 1);

  // where a one-wide tower runs into a bigger block: all four sides solid, and
  // the two diagonals on one side are empty
  if (up && !topLeft && !topRight && left && right && down && bottomLeft &&
      bottomRight)
    return GROUND_TWR_BETWEEN_UP;

  if (right && !topRight && !bottomRight && up && down && left && topLeft &&
      bottomLeft)
    return GROUND_TWR_BETWEEN_RIGHT;

  if (down && !bottomLeft && !bottomRight && up && left && right && topLeft &&
      topRight)
    return GROUND_TWR_BETWEEN_DOWN;

  if (left && !topLeft && !bottomLeft && up && down && right && topRight &&
      bottomRight)
    return GROUND_TWR_BETWEEN_LEFT;

  // inner corners. all four empty first, then first match wins
  if (up && down && left && right) {
    if (!topRight && !topLeft && !bottomRight && !bottomLeft)
      return GROUND_INNER_ALL;

    if (!topRight)
      return GROUND_INNER_TOP_RIGHT;

    if (!topLeft)
      return GROUND_INNER_TOP_LEFT;

    if (!bottomRight)
      return GROUND_INNER_BOTTOM_RIGHT;

    if (!bottomLeft)
      return GROUND_INNER_BOTTOM_LEFT;
  }
  // tower base sitting on a flat strip
  if (up && !down && left && right && !topLeft && !topRight && !bottomLeft &&
      !bottomRight)
    return GROUND_TWR_ON_PLATFORM;
  // neighbours as bits: up = 1, down = 2, left = 4, right = 8
  static const GroundType lookup[16] = {
      GROUND_SINGLE,      GROUND_TOWER_BOTTOM,   GROUND_TOWER_TOP,
      GROUND_TOWER_MID,   GROUND_PLATFORM_RIGHT, GROUND_BOTTOM_RIGHT,
      GROUND_TOP_RIGHT,   GROUND_RIGHT,          GROUND_PLATFORM_LEFT,
      GROUND_BOTTOM_LEFT, GROUND_TOP_LEFT,       GROUND_LEFT,
      GROUND_PLATFORM,    GROUND_BOTTOM,         GROUND_TOP,
      GROUND_MID};
  return lookup[up + 2 * down + 4 * left + 8 * right];
}

static void DrawSprite(Texture2D tex, Rectangle rectangle) {
  DrawTexturePro(tex, (Rectangle){0, 0, (float)tex.width, (float)tex.height},
                 rectangle, (Vector2){0, 0}, 0, WHITE);
}

static void DrawGround(const Level *level, int x, int y) {
  Texture2D tex = groundArt[ChooseGround(level, x, y)];
  // missing texture = invisible but still solid
  if (tex.id)
    DrawSprite(tex, (Rectangle){x * LEVEL_TILE_SIZE, y * LEVEL_TILE_SIZE,
                                LEVEL_TILE_SIZE, LEVEL_TILE_SIZE});
}
static void DrawCrystals(const Level *level, Rectangle view) {
  for (int i = 0; i < level->crystalCount; i++) {
    if (level->crystalTaken[i])
      continue;
    Rectangle r = level->crystals[i];
    if (!CheckCollisionRecs(r, view))
      continue;
    if (crystalArt.id)
      DrawSprite(crystalArt, r);
  }
}

// Each line of levels/levels.txt is "<display name> <file name>". If the name
// is the word LEVEL, the display name comes from the NAME line in the map file.
int Level_List(char names[][64]) {
  FILE *f = fopen("levels/levels.txt", "rb");
  indexCount = 0;
  if (!f)
    return 0; // the level menu shows "No levels found"
  char line[512], name[64], file[256], path[300];
  while (indexCount < MAX_LEVELS && fgets(line, sizeof line, f)) {
    // bad lines and missing map files are skipped without a word
    if (sscanf(line, "%63s %255s", name, file) != 2)
      continue;
    snprintf(path, sizeof path, "levels/%s", file);
    FILE *map = fopen(path, "rb");
    if (!map)
      continue;
    if (strcmp(name, "LEVEL") == 0) {
      name[0] = 0;
      while (fgets(line, sizeof line, map))
        if (sscanf(line, "NAME %63s", name) == 1)
          break;
    }
    fclose(map);
    if (!name[0])
      continue;
    strcpy(names[indexCount], name);
    strcpy(levelFiles[indexCount++], file);
  }
  fclose(f);
  return indexCount;
}

// single pass for spawn, finish and crystals. false if there's no usable spawn
// or too many crystals
static bool FindObjects(Level *level) {
  int spawnCount = 0;
  for (int y = 0; y < level->rows; y++) {
    for (int x = 0; x < level->columns; x++) {
      char c = level->cells[y][x];
      if (c == 'P') {
        spawnCount++;
        // start is the player's bottom-center: half a tile across, two tiles
        // down from the top-left of the P cell
        level->start = (Vector2){x * LEVEL_TILE_SIZE + 16,
                                 y * LEVEL_TILE_SIZE + 2 * LEVEL_TILE_SIZE};
        level->hasStart = true;
        // player is two tiles tall, so the cell under P has to be empty
        if (y + 1 >= level->rows || level->cells[y + 1][x] != '.') {
          TraceLog(LOG_WARNING,
                   "LEVEL: P needs one empty cell below at (%d,%d)", x, y);
          return false;
        }
      }
      if (c == 'E')
        level->hasEnd = true;
      if (c == '*') {
        // fixed-size arrays, so extras make the level invalid
        if (level->crystalCount >= LEVEL_MAX_CRYSTALS) {
          TraceLog(LOG_WARNING, "LEVEL: more than %d crystals",
                   LEVEL_MAX_CRYSTALS);
          return false;
        }
        level->crystals[level->crystalCount++] = (Rectangle){
            (float)(x * LEVEL_TILE_SIZE), (float)(y * LEVEL_TILE_SIZE),
            LEVEL_TILE_SIZE, LEVEL_TILE_SIZE};
      }
    }
  }
  if (spawnCount != 1)
    TraceLog(LOG_WARNING, "LEVEL: expected one P, found %d", spawnCount);
  // loads fine but can't be finished
  if (!level->hasEnd)
    TraceLog(LOG_WARNING, "LEVEL: no E finish tiles in this map");
  return spawnCount == 1;
}

// `rows` lines of exactly `columns` chars, then END_MAP
static bool ReadMap(FILE *file, Level *level) {
  char line[MAX_GRID + 16];
  for (int y = 0; y < level->rows; y++) {
    if (!fgets(line, sizeof line, file))
      return false;
    size_t length = strcspn(line, "\r\n");
    if (length != (size_t)level->columns) {
      TraceLog(LOG_WARNING, "LEVEL: map row %d has %d cells, expected %d", y,
               (int)length, level->columns);
      return false;
    }
    for (int x = 0; x < level->columns; x++) {
      char c = line[x];
      if (c != '#' && c != '.' && c != 'P' && c != '*' && c != 'E') {
        TraceLog(LOG_WARNING, "LEVEL: bad character '%c' at row %d, column %d",
                 c, y, x);
        return false;
      }
      level->cells[y][x] = c;
    }
  }
  if (!fgets(line, sizeof line, file))
    return false;
  return strncmp(line, "END_MAP", 7) == 0;
}

// header is CELL_SIZE, SIZE w h, MAP, then the grid
static bool ReadLevelFile(Level *level, const char *filename) {
  FILE *file = fopen(filename, "rb");
  if (!file) {
    TraceLog(LOG_WARNING, "LEVEL: cannot open %s", filename);
    return false;
  }
  char line[512];
  int cellSize = 0, width = 0, height = 0;
  bool foundMap = false;
  while (fgets(line, sizeof line, file)) {
    if (sscanf(line, "CELL_SIZE %d", &cellSize) == 1)
      continue;
    if (sscanf(line, "SIZE %d %d", &width, &height) == 2)
      continue;
    if (strncmp(line, "MAP", 3) == 0) {
      foundMap = true;
      break;
    }
  }
  bool ok = foundMap && cellSize == LEVEL_TILE_SIZE && width > 0 &&
            height > 0 && width <= MAX_GRID && height <= MAX_GRID;
  if (ok) {
    level->columns = width;
    level->rows = height;
    level->width = (float)(width * LEVEL_TILE_SIZE);
    level->height = (float)(height * LEVEL_TILE_SIZE);
    ok = ReadMap(file, level) && FindObjects(level);
  }
  fclose(file);
  if (!ok)
    TraceLog(LOG_WARNING, "LEVEL: invalid ASCII map or spawn: %s", filename);
  return ok;
}

bool Level_Load(Level *level, int index) {
  // wipe first so a failed load can't leave stale data around
  memset(level, 0, sizeof *level);
  // needs Level_List to have run, otherwise indexCount is 0
  if (index < 0 || index >= indexCount)
    return false;
  char path[300];
  snprintf(path, sizeof path, "levels/%s", levelFiles[index]);
  if (!ReadLevelFile(level, path)) {
    Level_Unload(level);
    return false;
  }
  LoadGroundArt();
  return true;
}

void Level_Unload(Level *level) { memset(level, 0, sizeof *level); }

void Level_UnloadArt(void) { UnloadGroundArt(); }

void Level_Draw(const Level *level, Rectangle view) {
  // visible cells plus a one cell margin
  int firstX = (int)(view.x / LEVEL_TILE_SIZE) - 1;
  int firstY = (int)(view.y / LEVEL_TILE_SIZE) - 1;
  int lastX = (int)((view.x + view.width) / LEVEL_TILE_SIZE) + 1;
  int lastY = (int)((view.y + view.height) / LEVEL_TILE_SIZE) + 1;
  if (firstX < 0)
    firstX = 0;
  if (firstY < 0)
    firstY = 0;
  if (lastX >= level->columns)
    lastX = level->columns - 1;
  if (lastY >= level->rows)
    lastY = level->rows - 1;
  for (int y = firstY; y <= lastY; y++)
    for (int x = firstX; x <= lastX; x++)
      if (IsWall(level, x, y))
        DrawGround(level, x, y);
  DrawCrystals(level, view);
  for (int y = firstY; y <= lastY; y++) {
    for (int x = firstX; x <= lastX; x++) {
      if (level->cells[y][x] != 'E')
        continue;
      Rectangle tile = {(float)(x * LEVEL_TILE_SIZE),
                        (float)(y * LEVEL_TILE_SIZE), LEVEL_TILE_SIZE,
                        LEVEL_TILE_SIZE};
      if (finishArt.id)
        DrawSprite(finishArt, tile);
    }
  }
}

// only checks the cells under the player, never the whole level
bool Level_TouchesTile(const Level *level, Rectangle player, char tile) {
  int left = (int)floorf(player.x / LEVEL_TILE_SIZE);
  int right = (int)floorf((player.x + player.width) / LEVEL_TILE_SIZE);
  int top = (int)floorf(player.y / LEVEL_TILE_SIZE);
  int bottom = (int)floorf((player.y + player.height) / LEVEL_TILE_SIZE);
  if (left < 0)
    left = 0;
  if (top < 0)
    top = 0;
  if (right >= level->columns)
    right = level->columns - 1;
  if (bottom >= level->rows)
    bottom = level->rows - 1;
  for (int y = top; y <= bottom; y++)
    for (int x = left; x <= right; x++)
      // the range includes cells we only touch at an edge, hence the exact test
      if (level->cells[y][x] == tile &&
          CheckCollisionRecs(
              player, (Rectangle){x * LEVEL_TILE_SIZE, y * LEVEL_TILE_SIZE,
                                  LEVEL_TILE_SIZE, LEVEL_TILE_SIZE}))
        return true;
  return false;
}

bool Level_TouchesFinish(const Level *level, Rectangle player) {
  return Level_TouchesTile(level, player, 'E');
}

int Level_CollectCrystals(Level *level, Rectangle player) {
  int collected = 0;
  for (int i = 0; i < level->crystalCount; i++) {
    if (!level->crystalTaken[i] &&
        CheckCollisionRecs(player, level->crystals[i])) {
      level->crystalTaken[i] = true;
      collected++;
    }
  }
  return collected;
}

// the one function here that touches the global player/events, which is why
// the file includes game.h
void Level_UpdateCrystals(void) {
  int got = Level_CollectCrystals(&level, player.box);
  if (got) {
    player.collected += got;
    Player_CoolDown(COOL_CRYSTAL * got);
    events.crystal = true;
  }
}
