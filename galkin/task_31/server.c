#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <errno.h>
#include <locale.h>
#include <signal.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>

#define MAX_CLIENTS 32

volatile sig_atomic_t stopped;

void on_signal(int sig)
{
    (void)sig;
    stopped = 1;
}

int write_all(int fd, const char *buf, size_t size)
{
    while (size > 0) {
        ssize_t n = write(fd, buf, size);
        if (n == -1) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        buf += n;
        size -= (size_t)n;
    }
    return 0;
}

int nonblock(int fd)
{
    int flags = fcntl(fd, F_GETFL);
    return flags == -1 ? -1 : fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

int main(void)
{
    struct sockaddr_un addr = {0};
    struct sigaction sa = {0};
    struct pollfd fds[MAX_CLIENTS + 1];
    int server, client, i, slot, failed = 0;
    char buf[1024];
    ssize_t n, j;

    setlocale(LC_CTYPE, "");
    signal(SIGPIPE, SIG_IGN);
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = on_signal;
    if (sigaction(SIGINT, &sa, NULL) == -1 ||
        sigaction(SIGTERM, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }
    for (i = 0; i <= MAX_CLIENTS; i++) {
        fds[i].fd = -1;
        fds[i].events = POLLIN;
        fds[i].revents = 0;
    }
    server = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server == -1) {
        perror("socket");
        return 1;
    }
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, "socket");
    if (unlink(addr.sun_path) == -1 && errno != ENOENT) {
        perror("unlink");
        close(server);
        return 1;
    }
    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(server);
        return 1;
    }
    fds[0].fd = server;
    if (nonblock(server) == -1 || listen(server, MAX_CLIENTS) == -1) {
        perror("listen/nonblock");
        failed = 1;
        goto finish;
    }
    while (!stopped) {
        if (poll(fds, MAX_CLIENTS + 1, 1000) == -1) {
            if (errno == EINTR)
                continue;
            perror("poll");
            failed = 1;
            break;
        }
        if (stopped)
            break;
        if (fds[0].revents & POLLIN) {
            client = accept(server, NULL, NULL);
            if (client >= 0) {
                for (slot = 1; slot <= MAX_CLIENTS; slot++)
                    if (fds[slot].fd == -1)
                        break;
                if (slot > MAX_CLIENTS) {
                    fprintf(stderr, "Too many clients\n");
                    close(client);
                } else if (nonblock(client) == -1) {
                    perror("nonblock");
                    close(client);
                } else {
                    fds[slot].fd = client;
                    fds[slot].revents = 0;
                }
            } else if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
                perror("accept");
                failed = 1;
                break;
            }
        }
        for (i = 1; i <= MAX_CLIENTS; i++) {
            if (fds[i].fd == -1 ||
                !(fds[i].revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL)))
                continue;
            n = read(fds[i].fd, buf, sizeof(buf));
            if (n > 0) {
                for (j = 0; j < n; j++)
                    buf[j] = (char)toupper((unsigned char)buf[j]);
                if (write_all(STDOUT_FILENO, buf, (size_t)n) == -1) {
                    perror("write");
                    failed = 1;
                    stopped = 1;
                    break;
                }
            } else if (n == 0 ||
                       (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK)) {
                if (n == -1)
                    perror("read");
                close(fds[i].fd);
                fds[i].fd = -1;
            }
        }
    }
finish:
    for (i = 0; i <= MAX_CLIENTS; i++)
        if (fds[i].fd != -1)
            close(fds[i].fd);
    unlink(addr.sun_path);
    return failed;
}
