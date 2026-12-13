CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -Werror
LDFLAGS = -lm

all: pacman

pacman: player.c pacman.o
	$(CC) $(CFLAGS) player.c pacman.o -o pacman $(LDFLAGS)

clean:
	rm -f pacman *.o.tmp
