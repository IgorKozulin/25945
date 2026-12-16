CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2
all: server client
server: server.c
	$(CC) $(CFLAGS) $< -o $@ -lrt
client: client.c
	$(CC) $(CFLAGS) $< -o $@
clean:
	rm -f server client socket
.PHONY: all clean
