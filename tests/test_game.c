#include "../src/game.h"
#include "../src/render.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            printf("FAILED %s:%d: %s\n", __func__, __LINE__, #condition);   \
            failures++;                                                     \
        }                                                                   \
    } while (0)

static Game new_game(Piece piece) {
    Game g;
    game_init(&g, DEFAULT_WIDTH, 1, 42);
    g.piece = piece;
    g.rotation = 0;
    g.x = 3;
    g.y = g.lowest_y = 1;
    return g;
}

static void fill_row(Game *g, int y, int gap) {
    for (int x = 0; x < g->width; x++) g->cells[y][x] = x == gap ? EMPTY : PIECE_J;
}

static int count_cells(const Game *g) {
    int count = 0;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < g->width; x++) count += g->cells[y][x] != EMPTY;
    return count;
}

static unsigned shape_mask(Piece piece, int rotation) {
    unsigned mask = 0;
    for (int i = 0; i < 4; i++) {
        int x, y;
        piece_square(piece, rotation, i, &x, &y);
        mask |= 1u << (y * 4 + x);
    }
    return mask;
}

static void test_rotations_are_distinct(void) {
    for (int p = 1; p <= PIECE_COUNT; p++) {
        for (int a = 0; a < 4; a++) {
            for (int b = a + 1; b < 4; b++) {
                bool same = shape_mask((Piece)p, a) == shape_mask((Piece)p, b);
                CHECK(same == (p == PIECE_O));
            }
        }
    }
}

static void test_turning_back_undoes_a_turn(void) {
    for (int p = 1; p <= PIECE_COUNT; p++) {
        Game g = new_game((Piece)p);
        g.y = 10;
        for (int turn = 0; turn < 4; turn++) game_rotate(&g, 1);
        CHECK(g.rotation == 0 && g.x == 3 && g.y == 10);
        game_rotate(&g, 1);
        game_rotate(&g, -1);
        CHECK(g.rotation == 0 && g.x == 3 && g.y == 10);
    }
}

static void test_walls_stop_pieces_even_at_the_top(void) {
    for (int width = MIN_WIDTH; width <= MAX_WIDTH; width++) {
        Game g;
        game_init(&g, width, 1, 7);
        g.piece = PIECE_I;
        g.x = 2;
        g.y = 0;
        while (game_move(&g, -1)) {}
        CHECK(g.x == 0);
        while (game_move(&g, 1)) {}
        CHECK(g.x == width - 4);
    }
}

static void test_wall_kick(void) {
    Game g = new_game(PIECE_I);
    g.y = 10;
    CHECK(game_rotate(&g, 1));
    while (game_move(&g, -1)) {}
    CHECK(g.x == -2); // upright against the wall
    CHECK(game_rotate(&g, 1));
    CHECK(g.x == 0);
}

static void test_blocked_rotation_changes_nothing(void) {
    Game g = new_game(PIECE_I);
    for (int y = 0; y < ROWS; y++) fill_row(&g, y, -1);
    for (int x = 3; x < 7; x++) g.cells[11][x] = EMPTY;
    g.y = 10;
    CHECK(!game_rotate(&g, 1));
    CHECK(g.rotation == 0 && g.x == 3 && g.y == 10);
}

static void test_line_clears_and_scores(void) {
    const int points[] = {0, 100, 300, 500, 800};
    for (int rows = 1; rows <= 4; rows++) {
        Game g = new_game(PIECE_I);
        g.level = g.start_level = 2;
        for (int i = 0; i < rows; i++) fill_row(&g, ROWS - 1 - i, 9);
        g.cells[ROWS - 1 - rows][0] = PIECE_T; // must move down with the cleared rows
        g.rotation = 1;
        g.x = 7;
        int fallen = game_ghost_y(&g) - g.y;
        game_hard_drop(&g);
        CHECK(g.lines == rows);
        CHECK(g.score == points[rows] * 2 + 2 * fallen);
        CHECK(count_cells(&g) == 1 + 4 - rows);
        CHECK(g.cells[ROWS - 1][0] == PIECE_T);
    }
}

static void test_separate_lines_clear_together(void) {
    Game g = new_game(PIECE_I);
    fill_row(&g, ROWS - 1, 9);
    fill_row(&g, ROWS - 3, 9);
    g.cells[ROWS - 2][4] = PIECE_S;
    g.rotation = 1;
    g.x = 7;
    game_hard_drop(&g);
    CHECK(g.lines == 2);
    CHECK(g.cells[ROWS - 1][4] == PIECE_S && g.cells[ROWS - 1][9] == PIECE_I);
    CHECK(count_cells(&g) == 3);
}

static void test_speed_never_stalls(void) {
    for (int level = 1; level <= MAX_LEVEL; level++) {
        CHECK(game_drop_interval_ms(level) > 0);
        if (level > 1) CHECK(game_drop_interval_ms(level) < game_drop_interval_ms(level - 1));
    }
    Game g = new_game(PIECE_I);
    g.lines = 499;
    fill_row(&g, ROWS - 1, 9);
    g.rotation = 1;
    g.x = 7;
    game_hard_drop(&g);
    CHECK(g.lines == 500 && g.level == MAX_LEVEL);
    int y = g.y;
    game_tick(&g, 20);
    CHECK(g.y > y);
}

static void test_gravity_and_lock_delay(void) {
    Game g = new_game(PIECE_O);
    game_tick(&g, 999);
    CHECK(g.y == 1);
    game_tick(&g, 1);
    CHECK(g.y == 2);

    g.y = g.lowest_y = game_ghost_y(&g);
    game_tick(&g, LOCK_DELAY_MS - 1);
    CHECK(count_cells(&g) == 0);
    CHECK(game_move(&g, 1)); // moving gives more time
    game_tick(&g, LOCK_DELAY_MS - 1);
    CHECK(count_cells(&g) == 0);
    game_tick(&g, 1);
    CHECK(count_cells(&g) == 4);
}

static void test_lock_cannot_be_delayed_forever(void) {
    Game g = new_game(PIECE_O);
    g.y = g.lowest_y = game_ghost_y(&g);
    int steps = 0;
    while (count_cells(&g) == 0 && steps < 1000) {
        game_move(&g, steps++ % 2 ? 1 : -1);
        game_tick(&g, 100);
    }
    CHECK(steps < 30);
}

static void test_hold(void) {
    Game g = new_game(PIECE_T);
    Piece next = g.queue[0];
    CHECK(game_hold(&g));
    CHECK(g.hold == PIECE_T && g.piece == next);
    CHECK(!game_hold(&g)); // once per piece
    game_hard_drop(&g);
    CHECK(game_hold(&g));
    CHECK(g.piece == PIECE_T && g.rotation == 0);
}

static void test_every_seven_pieces_are_different(void) {
    Game g;
    game_init(&g, DEFAULT_WIDTH, 1, 99);
    for (int bag = 0; bag < 50; bag++) {
        unsigned seen = 0;
        for (int i = 0; i < PIECE_COUNT; i++) {
            seen |= 1u << g.piece;
            memset(g.cells, EMPTY, sizeof g.cells);
            game_hard_drop(&g);
        }
        CHECK(seen == 0xFE);
    }
}

static void test_game_ends_at_the_top(void) {
    Game g = new_game(PIECE_O);
    int pieces = 0;
    while (!g.over && pieces < 100) {
        g.piece = PIECE_O;
        game_hard_drop(&g);
        pieces++;
    }
    CHECK(g.over);
    CHECK(pieces >= 10 && pieces <= 12); // ten squares fill the 20 visible rows
    Game before = g;
    game_tick(&g, 5000);
    game_hard_drop(&g);
    CHECK(!game_move(&g, 1) && !game_rotate(&g, 1) && !game_hold(&g) && !game_soft_drop(&g));
    CHECK(memcmp(&before, &g, sizeof g) == 0);
}

// Visible width of each line of a frame, ignoring colour codes.
static void check_frame(const char *frame, int columns) {
    int width = 0, rows = 1;
    for (const char *c = frame; *c; c++) {
        if (*c == '\x1b') {
            while (*c < '@' || *c == '[') c++;
        } else if (*c == '\n') {
            CHECK(width == columns);
            width = 0;
            rows++;
        } else if (*c != '\r' && ((unsigned char)*c & 0xC0) != 0x80) {
            width++;
        }
    }
    CHECK(width == columns);
    CHECK(rows == FRAME_ROWS);
}

static void test_random_play_keeps_the_rules(void) {
    static char frame[FRAME_SIZE];
    srand(1);
    for (int round = 0; round < 300; round++) {
        Game g;
        int width = MIN_WIDTH + round % (MAX_WIDTH - MIN_WIDTH + 1);
        game_init(&g, width, 1 + round % MAX_LEVEL, (uint32_t)round);
        int steps = 0;
        for (; !g.over && steps < 20000; steps++) {
            switch (rand() % 8) {
            case 0: game_move(&g, -1); break;
            case 1: game_move(&g, 1); break;
            case 2: game_rotate(&g, 1); break;
            case 3: game_rotate(&g, -1); break;
            case 4: game_soft_drop(&g); break;
            case 5: game_hard_drop(&g); break;
            case 6: game_hold(&g); break;
            default: game_tick(&g, rand() % 100); break;
            }
            if (g.over) break;
            for (int i = 0; i < 4; i++) {
                int x, y;
                piece_square(g.piece, g.rotation, i, &x, &y);
                x += g.x;
                y += g.y;
                CHECK(x >= 0 && x < width && y >= 0 && y < ROWS && g.cells[y][x] == EMPTY);
            }
            CHECK(count_cells(&g) % 2 == (g.lines * width) % 2);
        }
        CHECK(g.over);
        for (int screen = PLAYING; screen <= GAME_OVER; screen++) {
            render_frame(frame, &g, (Screen)screen, 123456);
            check_frame(frame, FRAME_COLUMNS(width));
        }
    }
}

int main(void) {
    test_rotations_are_distinct();
    test_turning_back_undoes_a_turn();
    test_walls_stop_pieces_even_at_the_top();
    test_wall_kick();
    test_blocked_rotation_changes_nothing();
    test_line_clears_and_scores();
    test_separate_lines_clear_together();
    test_speed_never_stalls();
    test_gravity_and_lock_delay();
    test_lock_cannot_be_delayed_forever();
    test_hold();
    test_every_seven_pieces_are_different();
    test_game_ends_at_the_top();
    test_random_play_keeps_the_rules();
    if (failures) {
        printf("%d checks failed\n", failures);
        return EXIT_FAILURE;
    }
    printf("All tests passed\n");
    return EXIT_SUCCESS;
}
