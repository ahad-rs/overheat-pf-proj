# Overheat

A 2D platformer in C (C11) and raylib. You play a FireMutant running from a
rising wall of water, collecting frost crystals while keeping your heat down.
Double jumps and FireBursts build heat, and at 100% you're overheated and can't
use them until you cool off.

Made for Programming Fundamentals LAB (CSP-121) at IoBM.

## Controls

| Key | Action |
| --- | --- |
| A / D | move |
| J | jump (also wall jump, and air jump once) |
| K | hold to charge, release for a FireBurst (A/D picks the direction) |
| S | fast fall |
| R | restart level |
| Esc | pause / back |
| F1 | debug overlay |
| F11 | fullscreen |

## Building

You need raylib and a C11 compiler. We use VS Code and Visual Studio (MSVC).
All asset paths are relative to the `resources/` folder, which `main.c` finds at
startup. If the game opens but is silent or invisible, the working directory or
`resources/` is wrong.

## Who owns what

| Person | Area | Files |
| --- | --- | --- |
| Adeena | Player | `player.c/.h` |
| Abdul | World | `level.c/.h`, `water.c/.h` |
| Mubashir | Graphics | `art.c/.h`, `fx.c/.h`, `render.c/.h` |
| Hamza | Game shell | `main.c`, `menus.c/.h`, `audio.c/.h`, `game.h` |

Check your own files first, then the "where your code meets everyone else's"
section.

## The files

**Player (`player.c`)**
Movement, gravity, jumps, wall jumps, FireBurst, heat. `Player_Update` runs
once per physics step and is the entry point. Tuning values are the `#define`s
at the top. Collision goes through `Level_TouchesTile`.

**World (`level.c`, `water.c`)**
`level.c` reads the ASCII maps, picks ground tiles from neighbouring cells,
handles tile collision, crystals and the finish tile. `water.c` moves the
chasing water and calls `PlayerDied()` on contact or if the player falls out of
the map.

**Graphics (`art.c`, `fx.c`, `render.c`)**
`art.c` draws the player (squash, stretch, tilt, eyes, breathing). `fx.c` holds
the dust, speed rings and death burst. `render.c` has the camera, HUD, UI font,
the wipe transition and the 1280x720 canvas.

**Game shell (`main.c`, `menus.c`, `audio.c`, `game.h`)**
`main.c` is the loop: fixed 240 Hz physics, the wipe state machine that handles
every start, death and finish, and `ProcessEvents`. `menus.c` has every screen.
`audio.c` has sound effects and music. `game.h` is the shared state everyone
includes.

## Where your code meets everyone else's

- **Events.** Player and level code never play sounds or spawn dust directly.
  They set flags in the `events` struct (`game.h`) and `ProcessEvents` in
  `main.c` turns them into sound and particles. To add an effect, add a flag in
  `GameEvents`, set it where it happens, and handle it in `ProcessEvents`.
- **Crystals** call `Player_CoolDown()` from `Level_UpdateCrystals`.
- **Death** from water goes through `PlayerDied()` in `main.c`.
- **Drawing the player.** `render.c` hands `art.c` a small `ArtPlayer` snapshot
  instead of the whole player struct.
- **Order in `LoadLevelNow`:** level, then `Player_Reset`, then `Water_Reset`.
  Each one reads the one before it.

## Level files

Levels live in `resources/levels/`. `levels.txt` has one line per level:
`<display name> <file name>`. Using the name `LEVEL` reads the name from the map
file instead.

Each map file has `CELL_SIZE 32`, `SIZE <w> <h>`, `MAP`, then exactly `<h>` rows
of `<w>` characters, then `END_MAP`:

| Char | Meaning |
| --- | --- |
| `#` | solid |
| `.` | empty |
| `P` | player spawn (the cell below must be empty) |
| `*` | crystal (3 max per level) |
| `E` | finish |

Bad maps are skipped, and the reason shows up in the console log.

## Assets

`resources/` holds `audio/` (wav and mp3), `tiles/` (ground PNGs plus
`crystal.png` and `finishline.png`), `fx/speedring.png`, `fonts/ui.ttf` and
`levels/`. Anything missing is skipped quietly, so check the log if something
doesn't show up.

## Before you push

- Keep `.h` files small, and put a function in a header only if another module
  calls it.
- Don't put a `Level` on the stack, it's 4 MB.
- Test your part in the whole game, not just alone.
