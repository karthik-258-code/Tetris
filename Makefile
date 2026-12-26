CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra

HEADERS = src/game.h src/platform.h src/render.h

tetris: src/main.c src/game.c src/render.c src/platform.c $(HEADERS)
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@

test: test_game
	./test_game

test_game: tests/test_game.c src/game.c src/render.c $(HEADERS)
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@

clean:
	rm -f tetris tetris.exe test_game test_game.exe

.PHONY: test clean
