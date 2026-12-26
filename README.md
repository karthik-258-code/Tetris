# Tetris in C

A complete Tetris game for the terminal, written in C11 with no libraries. It runs on Windows and Linux.

![A game in progress](docs/screenshot.png)

## Features

- Standard rotation, including wall kicks, so pieces turn next to walls and other pieces
- Hold, a preview of the next three pieces, and an outline showing where the piece will land
- Every set of seven pieces contains each shape once, so you never wait long for the one you need
- A short delay before a piece locks, so it can still slide into place
- 15 speed levels, pause, restart and a saved best score

## Build and run

You need GCC or Clang. On Windows, [MSYS2](https://www.msys2.org/) provides GCC.

```
gcc -std=c11 -O2 src/main.c src/game.c src/render.c src/platform.c -o tetris
```

Then run `.\tetris` on Windows or `./tetris` on Linux. With Make installed, `make` does the same.

The window must be at least 50 columns by 22 rows. The game pauses if it gets smaller.

| Option | Meaning |
| --- | --- |
| `--level N` | Starting level, 1 to 15 |
| `--width N` | Field width, 8 to 20. The default is 10 |

## Controls

| Key | Action |
| --- | --- |
| Left, Right or A, D | Move |
| Down or S | Drop faster |
| Up or W | Turn clockwise |
| Z | Turn counterclockwise |
| Space | Drop at once |
| C | Hold the piece for later |
| P | Pause |
| R | Restart, when paused or after the game |
| Q | Quit |

## Scoring

| Lines cleared at once | Points |
| --- | --- |
| 1 | 100 × level |
| 2 | 300 × level |
| 3 | 500 × level |
| 4 | 800 × level |

Dropping a piece faster adds 1 point per row, and dropping it at once adds 2 per row. The level goes up every 10 lines. Best scores are kept in your home folder in `.tetris_best_10`, with one file per field width.

## Code

| File | Contents |
| --- | --- |
| `src/game.c` | The rules, with no input, output or clock |
| `src/render.c` | Draws the game as text |
| `src/platform.c` | Terminal, keyboard and clock for each system |
| `src/main.c` | Options, the game loop and the best score |
| `tests/test_game.c` | Tests of the rules, including hundreds of random games |

Run the tests with `make test`, or without Make:

```
gcc -std=c11 tests/test_game.c src/game.c src/render.c -o test_game
```

and then run `test_game`.
