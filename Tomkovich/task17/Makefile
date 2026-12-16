CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2 -Wno-maybe-uninitialized
TARGET  = line_editor
EXE     = line_editor.exe
SRC     = main.c
OBJ     = $(SRC:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJ)

exe: $(EXE)

$(EXE): $(SRC)
	$(CC) $(CFLAGS) -o $(EXE) $(SRC)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET) $(EXE)

.PHONY: all exe clean