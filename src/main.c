#include "game.h"
#include "platform.h"
#include "render.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define FRAME_MS 15
#define MAX_STEP_MS 100 // so a stall, such as the computer sleeping, does not drop the piece

typedef struct {
    int width;
    int level;
} Options;

static void print_help(void) {
    printf("Usage: tetris [--level N] [--width N]\n\n"
           "  --level N   starting level, 1 to %d (default 1)\n"
           "  --width N   field width, %d to %d (default %d)\n\n"
           "Keys\n"
           "  Left, Right or A, D   move\n"
           "  Down or S             drop faster\n"
           "  Up or W               turn clockwise\n"
           "  Z                     turn counterclockwise\n"
           "  Space                 drop at once\n"
           "  C                     hold the piece for later\n"
           "  P                     pause\n"
           "  R                     restart, when paused or after the game\n"
           "  Q                     quit\n",
           MAX_LEVEL, MIN_WIDTH, MAX_WIDTH, DEFAULT_WIDTH);
}

static bool read_number(const char *text, int low, int high, int *value) {
    char *end;
    long number = strtol(text, &end, 10);
    if (end == text || *end != '\0' || number < low || number > high) return false;
    *value = (int)number;
    return true;
}

// Returns false if the program should not start, with *status as its exit code.
static bool read_options(int argc, char **argv, Options *options, int *status) {
    for (int i = 1; i < argc; i++) {
        bool level = strcmp(argv[i], "--level") == 0, width = strcmp(argv[i], "--width") == 0;
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_help();
            *status = EXIT_SUCCESS;
            return false;
        }
        bool valid = i + 1 < argc && ((level && read_number(argv[i + 1], 1, MAX_LEVEL, &options->level)) ||
                                      (width && read_number(argv[i + 1], MIN_WIDTH, MAX_WIDTH, &options->width)));
        if (!valid) {
            fprintf(stderr, "Invalid option: %s\nRun tetris --help to see the options.\n", argv[i]);
            *status = EXIT_FAILURE;
            return false;
        }
        i++;
    }
    return true;
}

// Each width has its own best score, because a wider field is a different game.
static bool best_score_path(char *path, size_t size, int width) {
    const char *home = getenv("HOME");
    if (!home || !*home) home = getenv("USERPROFILE");
    if (!home || !*home) return false;
    int length = snprintf(path, size, "%s/.tetris_best_%d", home, width);
    return length > 0 && (size_t)length < size;
}

static int load_best(int width) {
    char path[1024];
    int best = 0;
    FILE *file = best_score_path(path, sizeof path, width) ? fopen(path, "r") : NULL;
    if (file) {
        if (fscanf(file, "%9d", &best) != 1 || best < 0) best = 0;
        fclose(file);
    }
    return best;
}

static void save_best(int width, int best) {
    char path[1024];
    FILE *file = best_score_path(path, sizeof path, width) ? fopen(path, "w") : NULL;
    if (file) {
        fprintf(file, "%d\n", best);
        fclose(file);
    }
}

static void play_key(Game *g, int key) {
    switch (key) {
    case KEY_LEFT:
    case 'a': game_move(g, -1); break;
    case KEY_RIGHT:
    case 'd': game_move(g, 1); break;
    case KEY_DOWN:
    case 's': game_soft_drop(g); break;
    case KEY_UP:
    case 'w': game_rotate(g, 1); break;
    case 'z': game_rotate(g, -1); break;
    case ' ': game_hard_drop(g); break;
    case 'c': game_hold(g); break;
    default: break;
    }
}

static void run(const Options *options, Game *g, int *best) {
    static char frame[FRAME_SIZE], shown[FRAME_SIZE];
    uint32_t seed = (uint32_t)time(NULL) ^ (uint32_t)clock_ms();
    Screen screen = PLAYING;
    int shown_columns = 0, shown_rows = 0;
    uint64_t last = clock_ms();

    game_init(g, options->width, options->level, seed);
    while (!terminal_interrupted()) {
        for (int key; (key = read_key()) != KEY_NONE;) {
            if (key < 128) key = tolower(key);
            if (key == 'q' || key == KEY_CLOSED) return;
            if (key == 'p' && screen != GAME_OVER) {
                screen = screen == PAUSED ? PLAYING : PAUSED;
            } else if (key == 'r' && screen != PLAYING) {
                game_init(g, options->width, options->level, ++seed);
                screen = PLAYING;
            } else if (screen == PLAYING) {
                play_key(g, key);
            }
        }

        uint64_t now = clock_ms();
        int elapsed = now - last > MAX_STEP_MS ? MAX_STEP_MS : (int)(now - last);
        last = now;
        if (screen == PLAYING) game_tick(g, elapsed);
        if (g->score > *best) *best = g->score;
        if (g->over && screen != GAME_OVER) {
            screen = GAME_OVER;
            save_best(options->width, *best);
        }

        int columns, rows;
        terminal_size(&columns, &rows);
        bool resized = columns != shown_columns || rows != shown_rows;
        if (resized) fputs("\x1b[2J", stdout);
        shown_columns = columns;
        shown_rows = rows;

        if (columns && (columns < FRAME_COLUMNS(options->width) || rows < FRAME_ROWS)) {
            if (screen == PLAYING) screen = PAUSED;
            snprintf(frame, sizeof frame, "\x1b[HMake the window at least %d x %d", FRAME_COLUMNS(options->width), FRAME_ROWS);
        } else {
            render_frame(frame, g, screen, *best);
        }
        // Writing only what changed keeps the picture steady.
        if (resized || strcmp(frame, shown) != 0) {
            fputs(frame, stdout);
            fflush(stdout);
            strcpy(shown, frame);
        }
        sleep_ms(FRAME_MS);
    }
}

int main(int argc, char **argv) {
    Options options = {DEFAULT_WIDTH, 1};
    int status;
    if (!read_options(argc, argv, &options, &status)) return status;

    static char output[FRAME_SIZE];
    setvbuf(stdout, output, _IOFBF, sizeof output);
    if (!terminal_open()) {
        fprintf(stderr, "Tetris needs a terminal. On Windows, use Windows Terminal, PowerShell or Command Prompt.\n");
        return EXIT_FAILURE;
    }
    atexit(terminal_close);

    Game game;
    int best = load_best(options.width);
    run(&options, &game, &best);
    save_best(options.width, best);
    terminal_close();
    printf("Score %d, best %d\n", game.score, best);
    return EXIT_SUCCESS;
}
