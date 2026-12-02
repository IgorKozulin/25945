#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <errno.h>
#include <locale.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>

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

int main(void)
{
    struct sockaddr_un addr = {0};
    int server, client, failed = 0;
    char buf[1024];
    ssize_t n, i;

    setlocale(LC_CTYPE, "");
    signal(SIGPIPE, SIG_IGN);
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
    if (listen(server, 5) == -1) {
        perror("listen");
        close(server);
        unlink(addr.sun_path);
        return 1;
    }
    do {
        client = accept(server, NULL, NULL);
    } while (client == -1 && errno == EINTR);
    if (client == -1) {
        perror("accept");
        failed = 1;
    } else {
        while ((n = read(client, buf, sizeof(buf))) != 0) {
            if (n == -1) {
                if (errno == EINTR)
                    continue;
                perror("read");
                failed = 1;
                break;
            }
            for (i = 0; i < n; i++)
                buf[i] = (char)toupper((unsigned char)buf[i]);
            if (write_all(STDOUT_FILENO, buf, (size_t)n) == -1) {
                perror("write");
                failed = 1;
                break;
            }
        }
        close(client);
    }
    close(server);
    unlink(addr.sun_path);
    return failed;
}
