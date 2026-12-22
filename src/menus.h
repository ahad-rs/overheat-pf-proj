#ifndef MENUS_H
#define MENUS_H
// call when the screen changes so the cursor starts on the first item
void Menus_Reset(void);
// draws and updates whichever menu `menu` (game.h) points at
void Menus_Draw(void);
#endif
