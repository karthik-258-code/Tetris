// Terminal, keyboard and clock. The only code that differs between Windows and other systems.
#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include <stdint.h>

enum { KEY_NONE = 0, KEY_LEFT = 1000, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_CLOSED };

bool terminal_open(void);  // false if this is not a usable terminal
void terminal_close(void); // puts everything back; safe to call twice
void terminal_size(int *columns, int *rows);
bool terminal_interrupted(void); // Ctrl+C or the window was closed

int read_key(void); // a character, a KEY_ value, or KEY_NONE if nothing is waiting
uint64_t clock_ms(void);
void sleep_ms(int ms);

#endif
