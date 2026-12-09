#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include "shell.h"

int promptline(char *prompt, char *line, int sizline)
{
    int n = 0, full = 0;
    char c;
    ssize_t got;

    do {
        got = write(STDOUT_FILENO, prompt, strlen(prompt));
    } while (got == -1 && errno == EINTR);
    if (got == -1) {
        perror("write");
        return -1;
    }
    for (;;) {
        got = read(STDIN_FILENO, &c, 1);
        if (got == -1) {
            if (errno == EINTR)
                continue;
            perror("read");
            return -1;
        }
        if (got == 0 || c == '\n') {
            if (got > 0 && !full && n > 0 && line[n - 1] == '\\') {
                line[n - 1] = ' ';
                continue;
            }
            if (full) {
                fprintf(stderr, "Line too long\n");
                line[0] = '\n';
                line[1] = '\0';
                return 1;
            }
            if (got > 0) {
                if (n == sizline - 1) {
                    fprintf(stderr, "Line too long\n");
                    line[0] = '\n';
                    line[1] = '\0';
                    return 1;
                }
                line[n++] = c;
            }
            line[n] = '\0';
            return n;
        }
        if (n < sizline - 1)
            line[n++] = c;
        else
            full = 1;
    }
}
