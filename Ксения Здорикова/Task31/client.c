#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "./socket"

int main(int argc, char *argv[]) {
    const char *name = (argc > 1) ? argv[1] : "Client";
    int fd;
    struct sockaddr_un addr;
    char msg[512];
    int i;

    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        close(fd);
        exit(EXIT_FAILURE);
    }

    for (i = 0; i < 5; i++) {
        if (i == 0)
            snprintf(msg, sizeof(msg), "[%s] Hello from client!\n", name);
        else
            snprintf(msg, sizeof(msg), "[%s] This is a test message.\n", name);
        if (write(fd, msg, strlen(msg)) < 0) {
            perror("write");
            break;
        }
        usleep(300000);
    }

    close(fd);
    return 0;
}