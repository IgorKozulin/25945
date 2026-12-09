#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "/tmp/task31_socket"

int main(int argc, char *argv[])
{
    int socket_fd;
    int i;
    struct sockaddr_un address = {0};

    if (argc < 2) {
        printf("Использование: %s текст\n", argv[0]);
        return 1;
    }

    socket_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (socket_fd == -1) {
        perror("socket");
        return 1;
    }

    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, SOCKET_PATH);

    if (connect(socket_fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("connect");
        close(socket_fd);
        return 1;
    }

    for (i = 1; i < argc; i++) {
        if (i > 1) {
            write(socket_fd, " ", 1);
        }
        write(socket_fd, argv[i], strlen(argv[i]));
    }
    write(socket_fd, "\n", 1);

    close(socket_fd);
    return 0;
}
