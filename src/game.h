// Tetris rules. No input, output or clock here, so the tests can drive it directly.
#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>

#define VISIBLE_ROWS 20
#define HIDDEN_ROWS 2 // above the visible field, where pieces appear
#define ROWS (VISIBLE_ROWS + HIDDEN_ROWS)
#define MIN_WIDTH 8
#define MAX_WIDTH 20
#define DEFAULT_WIDTH 10
#define MAX_LEVEL 15
#define PREVIEW 3
#define LOCK_DELAY_MS 500
#define MAX_LOCK_RESETS 15

typedef enum { EMPTY, PIECE_I, PIECE_O, PIECE_T, PIECE_S, PIECE_Z, PIECE_J, PIECE_L } Piece;
#define PIECE_COUNT 7

typedef struct {
    uint8_t cells[ROWS][MAX_WIDTH]; // EMPTY or the Piece that filled the cell
    int width;

    Piece piece; // the falling piece
    int rotation, x, y;
    Piece hold; // EMPTY until something is held
    bool hold_used;
    Piece queue[PREVIEW + PIECE_COUNT]; // upcoming pieces
    int queued;

    int score, lines, level, start_level;
    bool over;

    int fall_ms;  // time since the last automatic drop
    int lock_ms;  // time spent resting on something
    int lock_resets;
    int lowest_y;
    uint32_t random;
} Game;

void game_init(Game *g, int width, int start_level, uint32_t seed);
void game_tick(Game *g, int elapsed_ms);

bool game_move(Game *g, int dx);
bool game_rotate(Game *g, int direction); // 1 = clockwise, -1 = counterclockwise
bool game_soft_drop(Game *g);
void game_hard_drop(Game *g);
bool game_hold(Game *g);

int game_ghost_y(const Game *g);      // where the piece would land
int game_drop_interval_ms(int level); // time per row

// Position of square i (0 to 3) of a piece, relative to its x and y.
void piece_square(Piece piece, int rotation, int i, int *x, int *y);

#endif
