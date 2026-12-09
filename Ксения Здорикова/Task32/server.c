#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <fcntl.h>
#include <aio.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "./socket"
#define MAX_CLIENTS 100

struct client {
    int fd;
    struct aiocb cb;
    char byte;
    int active;
    int id;
};

static volatile sig_atomic_t keep_running = 1;
static struct client clients[MAX_CLIENTS];
static int client_count = 0;
static int next_id = 1;

static void handle_signal(int sig) {
    (void)sig;
    keep_running = 0;
}

static int arm_read(struct client *c) {
    memset(&c->cb, 0, sizeof(c->cb));
    c->cb.aio_fildes = c->fd;
    c->cb.aio_buf = &c->byte;
    c->cb.aio_nbytes = 1;
    c->cb.aio_offset = 0;
    c->cb.aio_sigevent.sigev_notify = SIGEV_NONE;
    if (aio_read(&c->cb) == -1) {
        if (errno == EAGAIN || errno == EINPROGRESS)
            return 0;
        return -1;
    }
    return 0;
}

static void close_client(struct client *c, int reason_eof) {
    if (reason_eof)
        printf("[СЕРВЕР] Клиент %d отключился (EOF). Осталось: %d\n", c->id, client_count - 1);
    else
        printf("[СЕРВЕР] Клиент %d отключился (ошибка). Осталось: %d\n", c->id, client_count - 1);
    aio_cancel(c->fd, &c->cb);
    close(c->fd);
    c->fd = -1;
    c->active = 0;
    client_count--;
}

int main(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = -1;
        clients[i].active = 0;
    }

    int listen_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listen_fd == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);

    unlink(SOCKET_PATH);

    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(listen_fd);
        exit(EXIT_FAILURE);
    }

    if (listen(listen_fd, 10) == -1) {
        perror("listen");
        close(listen_fd);
        unlink(SOCKET_PATH);
        exit(EXIT_FAILURE);
    }

    int flags = fcntl(listen_fd, F_GETFL, 0);
    fcntl(listen_fd, F_SETFL, flags | O_NONBLOCK);

    printf("[СЕРВЕР] AIO-сервер запущен на %s\n", SOCKET_PATH);
    printf("[СЕРВЕР] Ctrl+C для остановки.\n");
    fflush(stdout);

    while (keep_running) {
        int new_fd;
        while ((new_fd = accept(listen_fd, NULL, NULL)) != -1) {
            int slot = -1;
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (clients[i].fd == -1) {
                    slot = i;
                    break;
                }
            }
            if (slot == -1) {
                close(new_fd);
                continue;
            }

            int cflags = fcntl(new_fd, F_GETFL, 0);
            fcntl(new_fd, F_SETFL, cflags & ~O_NONBLOCK);

            struct client *c = &clients[slot];
            c->fd = new_fd;
            c->active = 1;
            c->id = next_id++;
            client_count++;

            printf("[СЕРВЕР] Клиент %d подключён (slot=%d fd=%d). Всего: %d\n",
                   c->id, slot, new_fd, client_count);
            fflush(stdout);

            if (arm_read(c) == -1) {
                close_client(c, 0);
            }
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            struct client *c = &clients[i];
            if (c->fd == -1 || !c->active)
                continue;

            int err = aio_error(&c->cb);
            if (err == EINPROGRESS || err == EAGAIN)
                continue;

            if (err != 0 && err != ECANCELED) {
                close_client(c, 0);
                continue;
            }

            ssize_t n = aio_return(&c->cb);
            if (n > 0) {
                c->byte = (char)toupper((unsigned char)c->byte);
                write(STDOUT_FILENO, &c->byte, 1);
                if (c->byte == '\n')
                    fflush(stdout);
                if (arm_read(c) == -1)
                    close_client(c, 0);
            } else if (n == 0) {
                close_client(c, 1);
            } else {
                close_client(c, 0);
            }
        }

        usleep(10000);
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].fd != -1) {
            aio_cancel(clients[i].fd, &clients[i].cb);
            close(clients[i].fd);
            clients[i].fd = -1;
        }
    }

    close(listen_fd);
    unlink(SOCKET_PATH);

    return 0;
}