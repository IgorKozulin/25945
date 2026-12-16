TARGET = sigwait_demo
CC     = cc
CFLAGS = -std=c11 -Wall -Wextra -pedantic -O2 -g

SRC = main.c
OBJ = $(SRC:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(OBJ)

rebuild: clean all

.PHONY: all run clean rebuild