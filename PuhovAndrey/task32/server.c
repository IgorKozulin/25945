#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "/tmp/task32_socket"
#define MAX_CLIENTS 100

static volatile sig_atomic_t io_pending = 0;

static void handle_sigio(int signal_number)
{
    (void)signal_number;
    io_pending = 1;
}

static void make_async(int fd)
{
    int flags = fcntl(fd, F_GETFL);

    fcntl(fd, F_SETOWN, getpid());
    fcntl(fd, F_SETFL, flags | O_NONBLOCK | O_ASYNC);
}

int main(void)
{
    int server_fd;
    int clients[MAX_CLIENTS];
    int i;
    struct sockaddr_un address = {0};
    struct sigaction action = {0};
    sigset_t blocked;
    sigset_t old_mask;
    sigset_t wait_mask;

    for (i = 0; i < MAX_CLIENTS; i++) {
        clients[i] = -1;
    }

    sigemptyset(&blocked);
    sigaddset(&blocked, SIGIO);
    sigprocmask(SIG_BLOCK, &blocked, &old_mask);

    action.sa_handler = handle_sigio;
    sigemptyset(&action.sa_mask);
    sigaction(SIGIO, &action, NULL);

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

    make_async(server_fd);

    wait_mask = old_mask;
    sigdelset(&wait_mask, SIGIO);

    while (1) {
        int client_fd;

        while (!io_pending) {
            sigsuspend(&wait_mask);
        }
        io_pending = 0;

        while ((client_fd = accept(server_fd, NULL, NULL)) != -1) {
            make_async(client_fd);

            for (i = 0; i < MAX_CLIENTS; i++) {
                if (clients[i] == -1) {
                    clients[i] = client_fd;
                    break;
                }
            }

            if (i == MAX_CLIENTS) {
                close(client_fd);
            }
        }

        for (i = 0; i < MAX_CLIENTS; i++) {
            char buffer[256];
            ssize_t count;

            if (clients[i] == -1) {
                continue;
            }

            while ((count = read(clients[i], buffer, sizeof(buffer))) > 0) {
                ssize_t j;

                for (j = 0; j < count; j++) {
                    buffer[j] = (char)toupper((unsigned char)buffer[j]);
                }

                write(STDOUT_FILENO, buffer, (size_t)count);
            }

            if (count == 0 ||
                (count == -1 && errno != EAGAIN && errno != EWOULDBLOCK)) {
                close(clients[i]);
                clients[i] = -1;
            }
        }
    }
}
