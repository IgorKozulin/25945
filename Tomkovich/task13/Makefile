CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2
SRC = shell.c parseline.c promptline.c
all: shell
shell: $(SRC) shell.h
	$(CC) $(CFLAGS) $(SRC) -o $@
clean:
	rm -f shell
.PHONY: all clean
