CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2

all: server client

server: server.c
	$(CC) $(CFLAGS) -o server server.c

client: client.c
	$(CC) $(CFLAGS) -o client client.c

clean:
	rm -f server client /tmp/task31_socket

.PHONY: all clean
