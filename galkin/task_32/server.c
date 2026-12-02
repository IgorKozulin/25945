#define _POSIX_C_SOURCE 200809L
#define __EXTENSIONS__ 1
#define _DARWIN_C_SOURCE 1
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <errno.h>
#include <locale.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/ioctl.h>
#ifdef __sun
#include <sys/filio.h>
#endif

#define MAX_CLIENTS 32

volatile sig_atomic_t stopped;

void on_signal(int sig)
{
    if (sig != SIGIO)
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

int async_socket(int fd)
{
    int flags = fcntl(fd, F_GETFL), enabled = 1;
    if (flags == -1 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1 ||
        fcntl(fd, F_SETOWN, getpid()) == -1)
        return -1;
    return ioctl(fd, FIOASYNC, &enabled);
}

int main(void)
{
    struct sockaddr_un addr = {0};
    struct sigaction sa = {0};
    sigset_t blocked, oldmask, pending;
    int clients[MAX_CLIENTS];
    int server, client, i, slot, progress, failed = 0;
    char buf[1024];
    ssize_t n, j;

    setlocale(LC_CTYPE, "");
    signal(SIGPIPE, SIG_IGN);
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGIO);
    sigaddset(&blocked, SIGINT);
    sigaddset(&blocked, SIGTERM);
    if (sigprocmask(SIG_BLOCK, &blocked, &oldmask) == -1) {
        perror("sigprocmask");
        return 1;
    }
    sa.sa_mask = blocked;
    sa.sa_handler = on_signal;
    if (sigaction(SIGIO, &sa, NULL) == -1 ||
        sigaction(SIGINT, &sa, NULL) == -1 ||
        sigaction(SIGTERM, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }
    sigdelset(&oldmask, SIGIO);
    sigdelset(&oldmask, SIGINT);
    sigdelset(&oldmask, SIGTERM);
    for (i = 0; i < MAX_CLIENTS; i++)
        clients[i] = -1;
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
    if (listen(server, MAX_CLIENTS) == -1 || async_socket(server) == -1) {
        perror("listen/async_socket");
        failed = 1;
        goto finish;
    }
    while (!stopped) {
        if (sigpending(&pending) == -1) {
            perror("sigpending");
            failed = 1;
            break;
        }
        if (sigismember(&pending, SIGINT) || sigismember(&pending, SIGTERM))
            break;
        progress = 0;
        client = accept(server, NULL, NULL);
        if (client >= 0) {
            progress = 1;
            for (slot = 0; slot < MAX_CLIENTS; slot++)
                if (clients[slot] == -1)
                    break;
            if (slot == MAX_CLIENTS) {
                fprintf(stderr, "Too many clients\n");
                close(client);
            } else if (async_socket(client) == -1) {
                perror("async_socket");
                close(client);
            } else {
                clients[slot] = client;
            }
        } else if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
            perror("accept");
            failed = 1;
            break;
        }
        for (i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i] == -1)
                continue;
            n = read(clients[i], buf, sizeof(buf));
            if (n > 0) {
                progress = 1;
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
                close(clients[i]);
                clients[i] = -1;
            }
        }
        if (!progress && !stopped)
            sigsuspend(&oldmask);
    }
finish:
    for (i = 0; i < MAX_CLIENTS; i++)
        if (clients[i] != -1)
            close(clients[i]);
    close(server);
    unlink(addr.sun_path);
    return failed;
}
