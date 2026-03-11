// Simple Tetris clone (black & white) in C for Windows console
// Controls:
//   A / a / Left arrow  - move left
//   D / d / Right arrow - move right
//   S / s / Down arrow  - soft drop
//   W / w / Up arrow    - rotate clockwise
//   Q / q               - quit

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <conio.h>
#include <windows.h>

// Playfield width (visible cells). Increased for a wider playfield.
#define WIDTH 16  // was 10
#define HEIGHT 20
#define BOARD_W (WIDTH + 2)
#define BOARD_H (HEIGHT + 2)

// Use solid block and a light shaded cell for a visible grid.
static const char BLOCK = '\xDB'; // solid block
static const char EMPTY = '\xB0'; // light shade (░)

// Tetromino shapes (4 rotations, 4x4 grid flattened into 16 chars)
static const char *tetromino[7][4] = {
    // I
    {
        "    "
        "####"
        "    "
        "    ",
        "  # "
        "  # "
        "  # "
        "  # ",
        "    "
        "    "
        "####"
        "    ",
        " #  "
        " #  "
        " #  "
        " #  ",
    },
    // O
    {
        "    "
        " ## "
        " ## "
        "    ",
        "    "
        " ## "
        " ## "
        "    ",
        "    "
        " ## "
        " ## "
        "    ",
        "    "
        " ## "
        " ## "
        "    ",
    },
    // T
    {
        "    "
        " ###"
        "  # "
        "    ",
        "  # "
        " ## "
        "  # "
        "    ",
        "  # "
        " ###"
        "    "
        "    ",
        "  # "
        " ## "
        "  # "
        "    ",
    },
    // S
    {
        "    "
        "  ##"
        " ## "
        "    ",
        "  # "
        "  ##"
        "   #"
        "    ",
        "    "
        "  ##"
        " ## "
        "    ",
        " #  "
        " ## "
        "  # "
        "    ",
    },
    // Z
    {
        "    "
        " ## "
        "  ##"
        "    ",
        "   #"
        "  ##"
        "  # "
        "    ",
        "    "
        " ## "
        "  ##"
        "    ",
        "  # "
        " ## "
        " #  "
        "    ",
    },
    // J
    {
        "    "
        "#   "
        "### "
        "    ",
        " ## "
        " #  "
        " #  "
        "    ",
        "    "
        " ###"
        "   #"
        "    ",
        "  # "
        "  # "
        " ## "
        "    ",
    },
    // L
    {
        "    "
        "   #"
        " ###"
        "    ",
        " #  "
        " #  "
        " ## "
        "    ",
        "    "
        "### "
        "#   "
        "    ",
        " ## "
        "  # "
        "  # "
        "    ",
    }
};

static char board[BOARD_H][BOARD_W];

void set_cursor_position(int x, int y) {
    COORD pos = { (SHORT)x, (SHORT)y };
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), pos);
}

void clear_screen(void) {
    // clear using console API to reduce flicker
    COORD topLeft = {0, 0};
    DWORD written;
    CONSOLE_SCREEN_BUFFER_INFO s;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    GetConsoleScreenBufferInfo(h, &s);
    DWORD cells = s.dwSize.X * s.dwSize.Y;
    FillConsoleOutputCharacter(h, ' ', cells, topLeft, &written);
    FillConsoleOutputAttribute(h, s.wAttributes, cells, topLeft, &written);
    SetConsoleCursorPosition(h, topLeft);
}

void init_board(void) {
    for (int y = 0; y < BOARD_H; y++) {
        for (int x = 0; x < BOARD_W; x++) {
            if (y == BOARD_H - 1) {
                if (x == 0) board[y][x] = '\xC0'; // ╚
                else if (x == BOARD_W - 1) board[y][x] = '\xD9'; // ╝
                else board[y][x] = '\xC4'; // ═
            } else if (x == 0 || x == BOARD_W - 1) {
                board[y][x] = '\xB3'; // ║
            } else {
                board[y][x] = EMPTY;
            }
        }
    }
}

int collision(int px, int py, int tet, int rot) {
    const char *shape = tetromino[tet][rot];
    for (int yy = 0; yy < 4; yy++) {
        for (int xx = 0; xx < 4; xx++) {
            if (shape[yy * 4 + xx] != '#') continue;
            int bx = px + xx;
            int by = py + yy;
            if (by < 0) continue;
            if (bx < 0 || bx >= BOARD_W) return 1;
            // Treat the first row below the visible playfield as the floor.
            if (by >= HEIGHT) return 1;
            if (board[by][bx] != EMPTY) return 1;
        }
    }
    return 0;
}

void lock_piece(int px, int py, int tet, int rot) {
    const char *shape = tetromino[tet][rot];
    for (int yy = 0; yy < 4; yy++) {
        for (int xx = 0; xx < 4; xx++) {
            if (shape[yy * 4 + xx] != '#') continue;
            int bx = px + xx;
            int by = py + yy;
            if (by >= 0 && by < HEIGHT && bx >= 0 && bx < BOARD_W) {
                board[by][bx] = BLOCK;
            }
        }
    }
}

int clear_lines(void) {
    int lines = 0;
    for (int y = 0; y < HEIGHT; y++) {
        int full = 1;
        for (int x = 1; x < BOARD_W - 1; x++) {
            if (board[y][x] == EMPTY) { full = 0; break; }
        }
        if (full) {
            lines++;
            for (int yy = y; yy > 0; yy--) {
                for (int x = 1; x < BOARD_W - 1; x++) {
                    board[yy][x] = board[yy - 1][x];
                }
            }
            for (int x = 1; x < BOARD_W - 1; x++) {
                board[0][x] = EMPTY;
            }
        }
    }
    return lines;
}

void draw(int score, int level) {
    set_cursor_position(0, 0);
    printf("SCORE: %d   LEVEL: %d\n", score, level);
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < BOARD_W; x++) {
            char c = board[y][x];
            if (c == '|') putchar('|');
            else if (c == BLOCK) putchar(BLOCK);
            else putchar(' ');
        }
        putchar('\n');
    }
    // bottom boundary
    for (int x = 0; x < BOARD_W; x++) putchar('-');
    putchar('\n');
    printf("Controls: A/Left D/Right S/Down W/Up rotate Q/Quit\n");
}

int main(void) {
    // Ensure console uses code page 437 for box-drawing characters
    SetConsoleOutputCP(437);
    SetConsoleCP(437);

    srand((unsigned)time(NULL));
    init_board();
    int nextPiece = rand() % 7;
    int current = nextPiece;
    nextPiece = rand() % 7;
    int rotation = 0;
    int px = 3;
    int py = -2;
    int score = 0;
    int level = 1;
    int linesCleared = 0;
    int gameOver = 0;

    DWORD lastTick = GetTickCount();
    DWORD dropInterval = 500;

    clear_screen();

    while (!gameOver) {
        DWORD now = GetTickCount();
        if (now - lastTick > dropInterval) {
            lastTick = now;
            if (!collision(px, py + 1, current, rotation)) {
                py++;
            } else {
                lock_piece(px, py, current, rotation);
                int cleared = clear_lines();
                if (cleared > 0) {
                    score += cleared * 100;
                    linesCleared += cleared;
                    level = 1 + linesCleared / 10;
                    dropInterval = 500 - (level - 1) * 40;
                    if (dropInterval < 100) dropInterval = 100;
                }

                current = nextPiece;
                nextPiece = rand() % 7;
                rotation = 0;
                px = 3;
                py = -2;
                if (collision(px, py, current, rotation)) {
                    gameOver = 1;
                }
            }
        }

        if (_kbhit()) {
            int ch = _getch();
            if (ch == 0 || ch == 0xE0) {
                ch = _getch();
            }
            if (ch == 'q' || ch == 'Q') {
                break;
            }
            if (ch == 'a' || ch == 'A' || ch == 75) {
                if (!collision(px - 1, py, current, rotation)) px--;
            }
            if (ch == 'd' || ch == 'D' || ch == 77) {
                if (!collision(px + 1, py, current, rotation)) px++;
            }
            if (ch == 's' || ch == 'S' || ch == 80) {
                if (!collision(px, py + 1, current, rotation)) py++;
            }
            if (ch == 'w' || ch == 'W' || ch == 72) {
                int nextRot = (rotation + 1) % 4;
                if (!collision(px, py, current, nextRot)) rotation = nextRot;
            }
        }

        // draw board + active piece
        // create a copy so we do not modify the board each frame
        char frame[BOARD_H][BOARD_W];
        memcpy(frame, board, sizeof(frame));
        const char *shape = tetromino[current][rotation];
        for (int yy = 0; yy < 4; yy++) {
            for (int xx = 0; xx < 4; xx++) {
                if (shape[yy * 4 + xx] == '#') {
                    int bx = px + xx;
                    int by = py + yy;
                    if (by >= 0 && by < BOARD_H && bx >= 0 && bx < BOARD_W) {
                        frame[by][bx] = BLOCK;
                    }
                }
            }
        }

        set_cursor_position(0, 0);
        printf("SCORE: %d   LEVEL: %d   LINES: %d\n", score, level, linesCleared);

        // Top border
        putchar('\xDA');
        for (int x = 0; x < WIDTH; x++) {
            putchar('\xC4');
            if (x < WIDTH - 1) putchar('\xC2');
        }
        putchar('\xBF');
        putchar('\n');

        const char *nextShape = tetromino[nextPiece][0];
        const int SIDE_WIDTH = 24;
        for (int y = 0; y < HEIGHT; y++) {
            // Row content
            putchar('\xB3');
            for (int x = 0; x < WIDTH; x++) {
                char c = frame[y][x + 1];
                if (c != BLOCK && c != EMPTY) c = EMPTY;
                putchar(c);
                putchar('\xB3');
            }

            // Side panel (fixed width to clear previous text)
            int printed = 0;
            if (y == 1) {
                printed = printf("   NEXT:");
            } else if (y >= 2 && y < 6) {
                int py = y - 2;
                printed = printf("   ");
                for (int px = 0; px < 4; px++) {
                    putchar(nextShape[py * 4 + px] == '#' ? BLOCK : ' ');
                    printed++;
                }
            } else if (y == 8) {
                printed = printf("   Controls:");
            } else if (y == 9) {
                printed = printf("   A/Left   D/Right");
            } else if (y == 10) {
                printed = printf("   S/Down   W/Rotate");
            } else if (y == 11) {
                printed = printf("   Q = Quit");
            }
            for (int p = printed; p < SIDE_WIDTH; p++) putchar(' ');
            putchar('\n');

            // Row separator
            if (y < HEIGHT - 1) {
                putchar('\xC3');
                for (int x = 0; x < WIDTH; x++) {
                    putchar('\xC4');
                    if (x < WIDTH - 1) putchar('\xC5');
                }
                putchar('\xB4');
                putchar('\n');
            }
        }

        // Bottom border
        putchar('\xC0');
        for (int x = 0; x < WIDTH; x++) {
            putchar('\xC4');
            if (x < WIDTH - 1) putchar('\xC1');
        }
        putchar('\xD9');
        putchar('\n');

        Sleep(15);
    }

    set_cursor_position(0, BOARD_H + 3);
    printf("Game Over! Final SCORE: %d\n", score);
    printf("Press any key to exit...\n");
    _getch();
    return 0;
}
