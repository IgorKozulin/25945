#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 100
#define BUFFER_SIZE 1024

static volatile sig_atomic_t keepRunning = 1;

void stopServer(int signalNumber)
{
    (void)signalNumber;
    keepRunning = 0;
}

int main(void)
{
    struct sockaddr_un address;
    struct pollfd pollFds[MAX_CLIENTS + 1];
    int serverFd;

    signal(SIGINT, stopServer);
    signal(SIGTERM, stopServer);
    unlink(SOCKET_PATH);

    serverFd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (serverFd == -1) {
        perror("socket");
        return 1;
    }

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof(address.sun_path), "%s", SOCKET_PATH);

    if (bind(serverFd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("bind");
        close(serverFd);
        unlink(SOCKET_PATH);
        return 1;
    }

    if (listen(serverFd, 16) == -1) {
        perror("listen");
        close(serverFd);
        unlink(SOCKET_PATH);
        return 1;
    }

    pollFds[0].fd = serverFd;
    pollFds[0].events = POLLIN;
    pollFds[0].revents = 0;

    for (int i = 1; i <= MAX_CLIENTS; i++) {
        pollFds[i].fd = -1;
        pollFds[i].events = POLLIN;
        pollFds[i].revents = 0;
    }

    printf("[SERVER] Waiting for clients. Press Ctrl+C to stop.\n");

    while (keepRunning) {
        int ready = poll(pollFds, MAX_CLIENTS + 1, -1);

        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("poll");
            break;
        }

        if (pollFds[0].revents & POLLIN) {
            int clientFd = accept(serverFd, NULL, NULL);

            if (clientFd == -1) {
                if (errno != EINTR) {
                    perror("accept");
                }
            }
            else {
                int slot;

                for (slot = 1; slot <= MAX_CLIENTS; slot++) {
                    if (pollFds[slot].fd == -1) {
                        break;
                    }
                }

                if (slot <= MAX_CLIENTS) {
                    pollFds[slot].fd = clientFd;
                    pollFds[slot].events = POLLIN;
                    printf("[SERVER] Client connected (fd=%d).\n", clientFd);
                }
                else {
                    fprintf(stderr, "[SERVER] Too many clients.\n");
                    close(clientFd);
                }
            }
        }

        for (int i = 1; i <= MAX_CLIENTS; i++) {
            char buffer[BUFFER_SIZE];
            ssize_t bytesRead;

            if (pollFds[i].fd == -1 || pollFds[i].revents == 0) {
                continue;
            }

            bytesRead = read(pollFds[i].fd, buffer, sizeof(buffer));

            if (bytesRead <= 0) {
                if (bytesRead == -1 && errno != EINTR) {
                    perror("read");
                }

                close(pollFds[i].fd);
                pollFds[i].fd = -1;
                printf("[SERVER] Client disconnected.\n");
                continue;
            }

            for (ssize_t j = 0; j < bytesRead; j++) {
                buffer[j] = (char)toupper((unsigned char)buffer[j]);
            }

            size_t written = 0;
            while (written < (size_t)bytesRead) {
                ssize_t result = write(STDOUT_FILENO,
                                       buffer + written,
                                       (size_t)bytesRead - written);

                if (result == -1) {
                    if (errno == EINTR) {
                        continue;
                    }

                    perror("write");
                    break;
                }

                written += (size_t)result;
            }
        }
    }

    for (int i = 1; i <= MAX_CLIENTS; i++) {
        if (pollFds[i].fd != -1) {
            close(pollFds[i].fd);
        }
    }

    close(serverFd);
    unlink(SOCKET_PATH);
    return 0;
}
