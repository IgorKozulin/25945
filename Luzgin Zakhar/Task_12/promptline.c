#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include "shell.h"

int promptline(char *prompt, char *line, int sizline)
{
    size_t len = strlen(prompt);
    size_t sent = 0;
    int n = 0;

    while (sent < len) {
        ssize_t r = write(STDOUT_FILENO, prompt + sent, len - sent);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0)
            return -1;
        sent += (size_t)r;
    }

    /* Read one logical command line; backslash + newline continues it. */
    for (;;) {
        char c;
        ssize_t r = read(STDIN_FILENO, &c, 1);
        if (r < 0 && errno == EINTR)
            continue;
        if (r < 0) {
            perror("read");
            return -1;
        }
        if (r == 0) {
            line[n] = '\0';
            return n;
        }
        if (c == '\n' && n > 0 && line[n - 1] == '\\') {
            line[n - 1] = ' ';
            continue;
        }
        if (n >= sizline - 1) {
            fprintf(stderr, "line too long\n");
            while (c != '\n') {
                r = read(STDIN_FILENO, &c, 1);
                if (r < 0 && errno == EINTR)
                    continue;
                if (r <= 0)
                    break;
            }
            line[0] = '\0';
            return 1;
        }
        line[n++] = c;
        if (c == '\n') {
            line[n] = '\0';
            return n;
        }
    }
}
