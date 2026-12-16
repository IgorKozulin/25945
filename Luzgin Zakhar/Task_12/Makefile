CC = gcc
CFLAGS = -std=c99 -O2 -Wall -Wextra -pedantic
CPPFLAGS = -DDEBUG
TARGET = myshell
OBJS = shell.o promptline.o parseline.o

.PHONY: all clean
all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS)

%.o: %.c shell.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) $(OBJS)
