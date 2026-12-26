#include "render.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define RESET "\x1b[0m"
#define DIM "\x1b[90m"
#define BOLD "\x1b[1m"

// Colours from the 256-colour palette, close to the traditional ones.
static const int COLORS[PIECE_COUNT + 1] = {
    [PIECE_I] = 44, [PIECE_O] = 220, [PIECE_T] = 135, [PIECE_S] = 76, [PIECE_Z] = 196, [PIECE_J] = 33, [PIECE_L] = 208,
};

typedef struct {
    char *text;
    size_t length;
} Buffer;

static void add(Buffer *b, const char *format, ...) {
    va_list args;
    va_start(args, format);
    int written = vsnprintf(b->text + b->length, FRAME_SIZE - b->length, format, args);
    va_end(args);
    if (written > 0) {
        b->length += (size_t)written;
        if (b->length >= FRAME_SIZE) b->length = FRAME_SIZE - 1;
    }
}

static void add_block(Buffer *b, Piece piece) {
    add(b, "\x1b[48;5;%dm  " RESET, COLORS[piece]);
}

static bool piece_covers(Piece piece, int rotation, int px, int py, int x, int y) {
    for (int i = 0; i < 4; i++) {
        int sx, sy;
        piece_square(piece, rotation, i, &sx, &sy);
        if (px + sx == x && py + sy == y) return true;
    }
    return false;
}

// One row of a small piece picture, PANEL_WIDTH columns wide.
static void add_preview_row(Buffer *b, Piece piece, int row) {
    add(b, "  ");
    for (int x = 0; x < 4; x++) {
        // The I piece sits one row lower in its box than the others.
        int y = piece == PIECE_I ? row + 1 : row;
        if (piece != EMPTY && piece_covers(piece, 0, 0, 0, x, y)) add_block(b, piece);
        else add(b, "  ");
    }
    add(b, "%*s", PANEL_WIDTH - 10, "");
}

static void add_left_panel(Buffer *b, const Game *g, int row, int best) {
    switch (row) {
    case 0: add(b, "  %-*s", PANEL_WIDTH - 2, "HOLD"); break;
    case 1:
    case 2: add_preview_row(b, g->hold, row - 1); break;
    case 5: add(b, "  %-*s", PANEL_WIDTH - 2, "SCORE"); break;
    case 6: add(b, BOLD "  %-*d" RESET, PANEL_WIDTH - 2, g->score); break;
    case 8: add(b, "  %-*s", PANEL_WIDTH - 2, "BEST"); break;
    case 9: add(b, BOLD "  %-*d" RESET, PANEL_WIDTH - 2, best > g->score ? best : g->score); break;
    case 11: add(b, "  %-*s", PANEL_WIDTH - 2, "LEVEL"); break;
    case 12: add(b, BOLD "  %-*d" RESET, PANEL_WIDTH - 2, g->level); break;
    case 14: add(b, "  %-*s", PANEL_WIDTH - 2, "LINES"); break;
    case 15: add(b, BOLD "  %-*d" RESET, PANEL_WIDTH - 2, g->lines); break;
    default: add(b, "%*s", PANEL_WIDTH, ""); break;
    }
}

static void add_right_panel(Buffer *b, const Game *g, int row) {
    static const char *const KEYS[] = {"arrows move", "up    turn", "Z     back", "space drop", "C     hold", "P     pause", "Q     quit"};
    const int keys_start = 12;
    if (row == 0) {
        add(b, "  %-*s", PANEL_WIDTH - 2, "NEXT");
    } else if (row < 1 + PREVIEW * 3 && row % 3 != 0) {
        add_preview_row(b, g->queue[(row - 1) / 3], (row - 1) % 3);
    } else if (row >= keys_start && row < keys_start + (int)(sizeof KEYS / sizeof KEYS[0])) {
        add(b, DIM "  %-*s" RESET, PANEL_WIDTH - 2, KEYS[row - keys_start]);
    } else {
        add(b, "%*s", PANEL_WIDTH, "");
    }
}

static void add_field_row(Buffer *b, const Game *g, int row) {
    int y = row + HIDDEN_ROWS;
    int ghost_y = game_ghost_y(g);
    for (int x = 0; x < g->width; x++) {
        Piece cell = (Piece)g->cells[y][x];
        if (cell != EMPTY) add_block(b, cell);
        else if (g->over) add(b, "  ");
        else if (piece_covers(g->piece, g->rotation, g->x, g->y, x, y)) add_block(b, g->piece);
        else if (piece_covers(g->piece, g->rotation, g->x, ghost_y, x, y))
            add(b, "\x1b[38;5;%dm[]" RESET, COLORS[g->piece]);
        else add(b, DIM " ." RESET);
    }
}

static void add_message_row(Buffer *b, int columns, const char *text) {
    int left = (columns - (int)strlen(text)) / 2;
    add(b, BOLD "%*s%s%*s" RESET, left, "", text, columns - left - (int)strlen(text), "");
}

static void add_border(Buffer *b, int width, const char *left, const char *right) {
    add(b, "%*s%s", PANEL_WIDTH, "", left);
    for (int x = 0; x < width; x++) add(b, "\u2500\u2500");
    add(b, "%s%*s", right, PANEL_WIDTH, "");
}

void render_frame(char out[FRAME_SIZE], const Game *g, Screen screen, int best) {
    Buffer b = {out, 0};
    int columns = 2 * g->width;
    out[0] = '\0';
    add(&b, "\x1b[H");
    add_border(&b, g->width, "\u250c", "\u2510");
    for (int row = 0; row < VISIBLE_ROWS; row++) {
        add(&b, "\r\n");
        add_left_panel(&b, g, row, best);
        add(&b, "\u2502");
        if (screen == PAUSED) {
            // The field is hidden, so pausing is not a way to plan ahead.
            add_message_row(&b, columns, row == 9 ? "PAUSED" : row == 11 ? "P  continue" : row == 12 ? "R  restart" : "");
        } else if (screen == GAME_OVER && row >= 8 && row <= 13) {
            add_message_row(&b, columns, row == 9 ? "GAME OVER" : row == 11 ? "R  play again" : row == 12 ? "Q  quit" : "");
        } else {
            add_field_row(&b, g, row);
        }
        add(&b, "\u2502");
        add_right_panel(&b, g, row);
    }
    add(&b, "\r\n");
    add_border(&b, g->width, "\u2514", "\u2518");
}
