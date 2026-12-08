#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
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
    int fd, failed = 0;
    char buf[1024];
    ssize_t n;

    signal(SIGPIPE, SIG_IGN);
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket");
        return 1;
    }
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, "socket");
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(fd);
        return 1;
    }
    while ((n = read(STDIN_FILENO, buf, sizeof(buf))) != 0) {
        if (n == -1) {
            if (errno == EINTR)
                continue;
            perror("read");
            failed = 1;
            break;
        }
        if (write_all(fd, buf, (size_t)n) == -1) {
            perror("write");
            failed = 1;
            break;
        }
    }
    close(fd);
    return failed;
}
