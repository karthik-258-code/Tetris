#ifndef _WIN32
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#endif

#include "platform.h"

#include <signal.h>
#include <stdio.h>

// Use a separate screen, so the player's terminal history is untouched, and hide the cursor.
#define ENTER_SCREEN "\x1b[?1049h\x1b[?25l\x1b[2J"
#define LEAVE_SCREEN "\x1b[0m\x1b[?25h\x1b[?1049l"

static bool is_open;
static volatile sig_atomic_t interrupted;

bool terminal_interrupted(void) {
    return interrupted != 0;
}

#ifdef _WIN32

#include <conio.h>
#include <windows.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

static DWORD old_mode;
static UINT old_code_page;

static BOOL WINAPI on_console_event(DWORD event) {
    (void)event;
    interrupted = 1;
    return TRUE;
}

bool terminal_open(void) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD input_mode;
    if (!GetConsoleMode(out, &old_mode) || !GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &input_mode)) return false;
    if (!SetConsoleMode(out, old_mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) return false;
    old_code_page = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCtrlHandler(on_console_event, TRUE);
    is_open = true;
    fputs(ENTER_SCREEN, stdout);
    fflush(stdout);
    return true;
}

void terminal_close(void) {
    if (!is_open) return;
    is_open = false;
    fputs(LEAVE_SCREEN, stdout);
    fflush(stdout);
    SetConsoleOutputCP(old_code_page);
    SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), old_mode);
}

void terminal_size(int *columns, int *rows) {
    CONSOLE_SCREEN_BUFFER_INFO info;
    *columns = *rows = 0;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info)) {
        *columns = info.srWindow.Right - info.srWindow.Left + 1;
        *rows = info.srWindow.Bottom - info.srWindow.Top + 1;
    }
}

int read_key(void) {
    if (!_kbhit()) return KEY_NONE;
    int key = _getch();
    if (key == 3) return KEY_CLOSED; // Ctrl+C
    if (key != 0 && key != 0xE0) return key;
    switch (_getch()) { // arrow keys arrive as two codes
    case 72: return KEY_UP;
    case 75: return KEY_LEFT;
    case 77: return KEY_RIGHT;
    case 80: return KEY_DOWN;
    default: return KEY_NONE;
    }
}

uint64_t clock_ms(void) {
    return GetTickCount64();
}

void sleep_ms(int ms) {
    Sleep((DWORD)ms);
}

#else

#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static struct termios old_settings;

static void on_signal(int number) {
    (void)number;
    interrupted = 1;
}

bool terminal_open(void) {
    if (!isatty(STDOUT_FILENO) || tcgetattr(STDIN_FILENO, &old_settings) != 0) return false;
    struct termios raw = old_settings;
    raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0) return false;
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGHUP, on_signal);
    is_open = true;
    fputs(ENTER_SCREEN, stdout);
    fflush(stdout);
    return true;
}

void terminal_close(void) {
    if (!is_open) return;
    is_open = false;
    fputs(LEAVE_SCREEN, stdout);
    fflush(stdout);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &old_settings);
}

void terminal_size(int *columns, int *rows) {
    struct winsize size;
    *columns = *rows = 0;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0) {
        *columns = size.ws_col;
        *rows = size.ws_row;
    }
}

// Waits up to wait_ms for one byte. Returns -1 if there is none.
static int read_byte(int wait_ms) {
    fd_set ready;
    struct timeval timeout = {0, wait_ms * 1000};
    FD_ZERO(&ready);
    FD_SET(STDIN_FILENO, &ready);
    if (select(STDIN_FILENO + 1, &ready, NULL, NULL, &timeout) <= 0) return -1;
    unsigned char byte;
    return read(STDIN_FILENO, &byte, 1) == 1 ? byte : KEY_CLOSED;
}

int read_key(void) {
    int key = read_byte(0);
    if (key == -1) return KEY_NONE;
    if (key != 0x1b) return key;
    int next = read_byte(5); // arrow keys arrive as ESC [ A or ESC O A
    if (next != '[' && next != 'O') return KEY_NONE;
    switch (read_byte(5)) {
    case 'A': return KEY_UP;
    case 'B': return KEY_DOWN;
    case 'C': return KEY_RIGHT;
    case 'D': return KEY_LEFT;
    default: return KEY_NONE;
    }
}

uint64_t clock_ms(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}

void sleep_ms(int ms) {
    struct timespec time = {ms / 1000, (ms % 1000) * 1000000L};
    nanosleep(&time, NULL);
}

#endif
