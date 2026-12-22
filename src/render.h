#ifndef RENDER_H
#define RENDER_H
#include <stdbool.h>
// after InitWindow. false if the render texture couldn't be made
bool Render_InitCanvas(void);
void Render_BeginCanvas(void);
// scales to the window and presents. Calls BeginDrawing/EndDrawing itself, so
// main.c doesn't.
void Render_EndCanvas(void);
void Render_UnloadCanvas(void);
// world, player and HUD
void Render_Draw(void);
// once per rendered frame
void Render_Update(float dt);
#endif
