// Draws the game as text with ANSI colours.
#ifndef RENDER_H
#define RENDER_H

#include "game.h"

#define FRAME_SIZE 32768
#define FRAME_ROWS (VISIBLE_ROWS + 2)
#define PANEL_WIDTH 14
#define FRAME_COLUMNS(width) (2 * PANEL_WIDTH + 2 * (width) + 2)

typedef enum { PLAYING, PAUSED, GAME_OVER } Screen;

// Writes one full screen into out, starting at the top left corner.
void render_frame(char out[FRAME_SIZE], const Game *g, Screen screen, int best);

#endif
