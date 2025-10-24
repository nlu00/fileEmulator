CC = gcc
CFLAGS = -Wall -Wextra -pedantic -std=c99

fs_emulator: fs_emulator.c
	$(CC) $(CFLAGS) -o fs_emulator fs_emulator.c

clean:
	rm -f fs_emulator