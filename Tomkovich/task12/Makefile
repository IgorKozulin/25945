CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2 -DDEBUG
TARGET = shell
SRC = shell.c parseline.c promptline.c

all: $(TARGET)
$(TARGET): $(SRC) shell.h
	$(CC) $(CFLAGS) $(SRC) -o $@
clean:
	rm -f $(TARGET)
.PHONY: all clean
