#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "/tmp/task31_socket"

int main(void)
{
    int server_fd;
    int max_fd;
    fd_set all_fds;
    struct sockaddr_un address = {0};

    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, SOCKET_PATH);

    unlink(SOCKET_PATH);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("bind");
        return 1;
    }

    if (listen(server_fd, 10) == -1) {
        perror("listen");
        return 1;
    }

    FD_ZERO(&all_fds);
    FD_SET(server_fd, &all_fds);
    max_fd = server_fd;

    while (1) {
        fd_set read_fds = all_fds;
        int fd;

        if (select(max_fd + 1, &read_fds, NULL, NULL, NULL) == -1) {
            perror("select");
            break;
        }

        for (fd = 0; fd <= max_fd; fd++) {
            if (!FD_ISSET(fd, &read_fds)) {
                continue;
            }

            if (fd == server_fd) {
                int client_fd = accept(server_fd, NULL, NULL);

                if (client_fd != -1 && client_fd < FD_SETSIZE) {
                    FD_SET(client_fd, &all_fds);
                    if (client_fd > max_fd) {
                        max_fd = client_fd;
                    }
                }
            } else {
                char buffer[256];
                ssize_t count = read(fd, buffer, sizeof(buffer));

                if (count <= 0) {
                    close(fd);
                    FD_CLR(fd, &all_fds);
                } else {
                    ssize_t i;

                    for (i = 0; i < count; i++) {
                        buffer[i] = (char)toupper((unsigned char)buffer[i]);
                    }

                    write(STDOUT_FILENO, buffer, (size_t)count);
                }
            }
        }
    }

    close(server_fd);
    unlink(SOCKET_PATH);
    return 0;
}
