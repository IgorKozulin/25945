#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./socket"
#define BUFFER_SIZE 1024

int main(void)
{
    struct sockaddr_un address;
    char buffer[BUFFER_SIZE];
    int socketFd;

    signal(SIGPIPE, SIG_IGN);

    socketFd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (socketFd == -1) {
        perror("socket");
        return 1;
    }

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof(address.sun_path), "%s", SOCKET_PATH);

    if (connect(socketFd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("connect");
        close(socketFd);
        return 1;
    }

    printf("Enter text to send to the server (Ctrl+D to finish):\n");

    while (fgets(buffer, sizeof(buffer), stdin) != NULL) {
        size_t length = strlen(buffer);
        size_t sent = 0;

        while (sent < length) {
            ssize_t result = write(socketFd, buffer + sent, length - sent);

            if (result == -1) {
                if (errno == EINTR) {
                    continue;
                }

                perror("write");
                close(socketFd);
                return 1;
            }

            sent += (size_t)result;
        }
    }

    close(socketFd);
    return 0;
}
