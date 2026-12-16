#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"
#define BUFFER_SIZE 1024

static int server_fd = -1;

void cleanup(int signalNumber)
{
    (void)signalNumber;

    if (server_fd >= 0) {
        close(server_fd);
    }

    unlink(SOCKET_PATH);
    _exit(0);
}

int writeAll(int fd, const char *buffer, size_t length)
{
    size_t written = 0;

    while (written < length) {
        ssize_t result = write(fd, buffer + written, length - written);

        if (result == -1) {
            if (errno == EINTR) {
                continue;
            }

            return -1;
        }

        written += (size_t)result;
    }

    return 0;
}

int main(void)
{
    struct sockaddr_un address;
    char buffer[BUFFER_SIZE];
    int clientFd;
    ssize_t bytesRead;

    signal(SIGINT, cleanup);
    signal(SIGTERM, cleanup);
    unlink(SOCKET_PATH);

    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof(address.sun_path), "%s", SOCKET_PATH);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("bind");
        cleanup(0);
    }

    if (listen(server_fd, 5) == -1) {
        perror("listen");
        cleanup(0);
    }

    printf("[SERVER] Waiting for a client on %s\n", SOCKET_PATH);

    clientFd = accept(server_fd, NULL, NULL);
    if (clientFd == -1) {
        perror("accept");
        cleanup(0);
    }

    while (1) {
        bytesRead = read(clientFd, buffer, sizeof(buffer));

        if (bytesRead == 0) {
            break;
        }

        if (bytesRead == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("read");
            break;
        }

        for (ssize_t i = 0; i < bytesRead; i++) {
            buffer[i] = (char)toupper((unsigned char)buffer[i]);
        }

        if (writeAll(STDOUT_FILENO, buffer, (size_t)bytesRead) == -1) {
            perror("write");
            break;
        }
    }

    close(clientFd);
    close(server_fd);
    server_fd = -1;
    unlink(SOCKET_PATH);

    return 0;
}
