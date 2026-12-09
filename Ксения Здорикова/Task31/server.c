#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 64
#define BUF_SIZE 1024

static volatile sig_atomic_t running = 1;

static void handle_sigint(int sig) {
    (void)sig;
    running = 0;
}

int main(void) {
    int server_fd;
    struct sockaddr_un addr;
    struct pollfd fds[MAX_CLIENTS + 1];
    int nfds = 1;
    int i;
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigaction(SIGINT, &sa, NULL);

    unlink(SOCKET_PATH);

    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 16) < 0) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        exit(EXIT_FAILURE);
    }

    for (i = 0; i <= MAX_CLIENTS; i++) {
        fds[i].fd = -1;
        fds[i].events = 0;
        fds[i].revents = 0;
    }
    fds[0].fd = server_fd;
    fds[0].events = POLLIN;

    printf("[СЕРВЕР] Запущен. Ожидание подключений на %s...\n", SOCKET_PATH);
    printf("[СЕРВЕР] Нажмите Ctrl+C для остановки.\n");
    fflush(stdout);

    while (running) {
        int ret = poll(fds, nfds, 1000);
        if (ret < 0) {
            if (errno == EINTR) continue;
            perror("poll");
            break;
        }
        if (ret == 0) continue;

        for (i = 0; i < nfds; i++) {
            if (fds[i].fd == -1) continue;
            if (!(fds[i].revents & POLLIN)) continue;

            if (fds[i].fd == server_fd) {
                int client_fd = accept(server_fd, NULL, NULL);
                if (client_fd < 0) {
                    if (errno == EINTR) continue;
                    perror("accept");
                    continue;
                }
                int slot = -1;
                int j;
                for (j = 1; j <= MAX_CLIENTS; j++) {
                    if (fds[j].fd == -1) { slot = j; break; }
                }
                if (slot == -1) {
                    close(client_fd);
                    continue;
                }
                fds[slot].fd = client_fd;
                fds[slot].events = POLLIN;
                if (slot >= nfds) nfds = slot + 1;

                int count = 0;
                for (j = 1; j < nfds; j++)
                    if (fds[j].fd != -1) count++;
                printf("[СЕРВЕР] Новый клиент подключен (fd=%d). Всего: %d\n", client_fd, count);
                fflush(stdout);
            } else {
                char buf[BUF_SIZE];
                ssize_t n = read(fds[i].fd, buf, sizeof(buf) - 1);
                if (n > 0) {
                    buf[n] = '\0';
                    ssize_t k;
                    for (k = 0; k < n; k++) buf[k] = (char)toupper((unsigned char)buf[k]);
                    printf("[Клиент %d]: %s\n", fds[i].fd, buf);
                    fflush(stdout);
                } else if (n == 0 || (n < 0 && errno != EINTR)) {
                    int fd = fds[i].fd;
                    close(fd);
                    fds[i].fd = -1;
                    fds[i].events = 0;
                    fds[i].revents = 0;
                    while (nfds > 1 && fds[nfds - 1].fd == -1) nfds--;
                    int count = 0;
                    int j;
                    for (j = 1; j < nfds; j++)
                        if (fds[j].fd != -1) count++;
                    printf("[СЕРВЕР] Клиент %d отключился.\n", fd);
                    printf("[СЕРВЕР] Осталось клиентов: %d\n", count);
                    fflush(stdout);
                }
            }
        }
    }

    for (i = 0; i <= MAX_CLIENTS; i++)
        if (fds[i].fd != -1) close(fds[i].fd);
    unlink(SOCKET_PATH);
    return 0;
}