#include "game.h"

#include <string.h>

typedef struct {
    int8_t x, y;
} Point;

// Squares of each piece before rotation, with y pointing down.
static const Point SHAPES[PIECE_COUNT + 1][4] = {
    [PIECE_I] = {{0, 1}, {1, 1}, {2, 1}, {3, 1}},
    [PIECE_O] = {{1, 0}, {2, 0}, {1, 1}, {2, 1}},
    [PIECE_T] = {{1, 0}, {0, 1}, {1, 1}, {2, 1}},
    [PIECE_S] = {{1, 0}, {2, 0}, {0, 1}, {1, 1}},
    [PIECE_Z] = {{0, 0}, {1, 0}, {1, 1}, {2, 1}},
    [PIECE_J] = {{0, 0}, {0, 1}, {1, 1}, {2, 1}},
    [PIECE_L] = {{2, 0}, {0, 1}, {1, 1}, {2, 1}},
};

// Wall kicks of the Super Rotation System: positions to try, in order, when turning clockwise
// from each rotation. Here y points up, as in the published tables. Turning back uses the
// same offsets negated.
#define KICKS 5
static const Point KICKS_I[4][KICKS] = {
    {{0, 0}, {-2, 0}, {1, 0}, {-2, -1}, {1, 2}},
    {{0, 0}, {-1, 0}, {2, 0}, {-1, 2}, {2, -1}},
    {{0, 0}, {2, 0}, {-1, 0}, {2, 1}, {-1, -2}},
    {{0, 0}, {1, 0}, {-2, 0}, {1, -2}, {-2, 1}},
};
static const Point KICKS_OTHER[4][KICKS] = {
    {{0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2}},
    {{0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2}},
    {{0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2}},
    {{0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2}},
};

static int box_size(Piece piece) {
    return piece == PIECE_I || piece == PIECE_O ? 4 : 3;
}

void piece_square(Piece piece, int rotation, int i, int *x, int *y) {
    *x = SHAPES[piece][i].x;
    *y = SHAPES[piece][i].y;
    if (piece == PIECE_O) return;
    for (int turn = 0; turn < rotation; turn++) {
        int old_x = *x;
        *x = box_size(piece) - 1 - *y;
        *y = old_x;
    }
}

static bool fits(const Game *g, Piece piece, int rotation, int px, int py) {
    for (int i = 0; i < 4; i++) {
        int x, y;
        piece_square(piece, rotation, i, &x, &y);
        x += px;
        y += py;
        if (x < 0 || x >= g->width || y < 0 || y >= ROWS || g->cells[y][x] != EMPTY) return false;
    }
    return true;
}

static bool grounded(const Game *g) {
    return !fits(g, g->piece, g->rotation, g->x, g->y + 1);
}

// xorshift32
static uint32_t next_random(Game *g) {
    g->random ^= g->random << 13;
    g->random ^= g->random >> 17;
    g->random ^= g->random << 5;
    return g->random;
}

// Adds all seven pieces in random order, so no piece stays away for long.
static void add_bag(Game *g) {
    Piece *bag = &g->queue[g->queued];
    for (int i = 0; i < PIECE_COUNT; i++) bag[i] = (Piece)(i + 1);
    for (int i = PIECE_COUNT - 1; i > 0; i--) {
        int j = (int)(next_random(g) % (uint32_t)(i + 1));
        Piece swap = bag[i];
        bag[i] = bag[j];
        bag[j] = swap;
    }
    g->queued += PIECE_COUNT;
}

static Piece take_next(Game *g) {
    Piece next = g->queue[0];
    g->queued--;
    memmove(g->queue, g->queue + 1, (size_t)g->queued * sizeof g->queue[0]);
    if (g->queued <= PREVIEW) add_bag(g);
    return next;
}

static void spawn(Game *g, Piece piece) {
    g->piece = piece;
    g->rotation = 0;
    g->x = (g->width - box_size(piece)) / 2;
    g->y = 0;
    g->fall_ms = 0;
    g->lock_ms = 0;
    g->lock_resets = 0;
    if (!fits(g, piece, 0, g->x, g->y)) {
        g->over = true;
        return;
    }
    if (!grounded(g)) g->y++; // show part of the piece right away
    g->lowest_y = g->y;
}

static int clear_lines(Game *g) {
    int cleared = 0;
    for (int y = ROWS - 1; y >= 0; y--) {
        bool full = true;
        for (int x = 0; x < g->width; x++) full = full && g->cells[y][x] != EMPTY;
        if (full) {
            cleared++;
        } else if (cleared > 0) {
            memcpy(g->cells[y + cleared], g->cells[y], sizeof g->cells[y]);
        }
    }
    for (int y = 0; y < cleared; y++) memset(g->cells[y], EMPTY, sizeof g->cells[y]);
    return cleared;
}

static void lock(Game *g) {
    static const int POINTS[] = {0, 100, 300, 500, 800};
    bool visible = false;
    for (int i = 0; i < 4; i++) {
        int x, y;
        piece_square(g->piece, g->rotation, i, &x, &y);
        g->cells[g->y + y][g->x + x] = (uint8_t)g->piece;
        visible = visible || g->y + y >= HIDDEN_ROWS;
    }

    int cleared = clear_lines(g);
    g->score += POINTS[cleared] * g->level;
    g->lines += cleared;
    int level = g->start_level + g->lines / 10;
    g->level = level < MAX_LEVEL ? level : MAX_LEVEL;

    if (!visible) {
        g->over = true;
        return;
    }
    g->hold_used = false;
    spawn(g, take_next(g));
}

// Moving a resting piece gives more time before it locks, but only so often.
static void after_move(Game *g) {
    if (g->lock_resets < MAX_LOCK_RESETS) {
        g->lock_resets++;
        g->lock_ms = 0;
    }
}

static void fall_one(Game *g) {
    g->y++;
    g->fall_ms = 0;
    if (g->y > g->lowest_y) {
        g->lowest_y = g->y;
        g->lock_ms = 0;
        g->lock_resets = 0;
    }
}

void game_init(Game *g, int width, int start_level, uint32_t seed) {
    memset(g, 0, sizeof *g);
    g->width = width;
    g->level = g->start_level = start_level;
    g->random = seed ? seed : 1; // xorshift never leaves 0
    add_bag(g);
    spawn(g, take_next(g));
}

int game_drop_interval_ms(int level) {
    static const int INTERVALS[MAX_LEVEL] = {1000, 793, 618, 473, 355, 262, 190, 135, 94, 64, 43, 28, 18, 11, 7};
    return INTERVALS[level - 1];
}

void game_tick(Game *g, int elapsed_ms) {
    if (g->over) return;
    if (grounded(g)) {
        g->lock_ms += elapsed_ms;
        if (g->lock_ms >= LOCK_DELAY_MS) lock(g);
        return;
    }
    int interval = game_drop_interval_ms(g->level);
    int time = g->fall_ms + elapsed_ms;
    while (time >= interval && !grounded(g)) {
        fall_one(g);
        time -= interval;
    }
    g->fall_ms = grounded(g) ? 0 : time;
}

bool game_move(Game *g, int dx) {
    if (g->over || !fits(g, g->piece, g->rotation, g->x + dx, g->y)) return false;
    g->x += dx;
    after_move(g);
    return true;
}

bool game_rotate(Game *g, int direction) {
    if (g->over || g->piece == PIECE_O) return false;
    int target = (g->rotation + direction + 4) % 4;
    const Point(*table)[KICKS] = g->piece == PIECE_I ? KICKS_I : KICKS_OTHER;
    const Point *kicks = table[direction > 0 ? g->rotation : target];

    for (int i = 0; i < KICKS; i++) {
        int x = g->x + direction * kicks[i].x;
        int y = g->y - direction * kicks[i].y;
        if (fits(g, g->piece, target, x, y)) {
            g->x = x;
            g->y = y;
            g->rotation = target;
            after_move(g);
            return true;
        }
    }
    return false;
}

bool game_soft_drop(Game *g) {
    if (g->over || grounded(g)) return false;
    fall_one(g);
    g->score += 1;
    return true;
}

void game_hard_drop(Game *g) {
    if (g->over) return;
    int landing = game_ghost_y(g);
    g->score += 2 * (landing - g->y);
    g->y = landing;
    lock(g);
}

bool game_hold(Game *g) {
    if (g->over || g->hold_used) return false;
    Piece held = g->hold;
    g->hold = g->piece;
    g->hold_used = true;
    spawn(g, held == EMPTY ? take_next(g) : held);
    return true;
}

int game_ghost_y(const Game *g) {
    int y = g->y;
    while (fits(g, g->piece, g->rotation, g->x, y + 1)) y++;
    return y;
}
