#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include "shell.h"

char *infile, *outfile, *appfile;
struct command cmds[MAXCMDS];
char bkgrnd;

int main(int argc, char *argv[])
{
    char line[1024];
    char prompt[128];
    int ncmds;
    (void)argc;

    snprintf(prompt, sizeof(prompt), "[%s] ", argv[0]);

    for (;;) {
        /* Reap already-finished background children without waiting. */
        while (waitpid(-1, NULL, WNOHANG) > 0)
            ;

        if (promptline(prompt, line, sizeof(line)) <= 0)
            break;

        ncmds = parseline(line);
        if (ncmds <= 0)
            continue;

        int unsupported = infile || outfile || appfile;
        for (int i = 0; i < ncmds; ++i)
            if (cmds[i].cmdflag)
                unsupported = 1;

        if (unsupported) {
            fprintf(stderr, "pipes and redirection are not supported yet\n");
            continue;
        }

#ifdef DEBUG
        fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
#endif

        for (int i = 0; i < ncmds; ++i) {
            pid_t pid = fork();

            if (pid < 0) {
                perror("fork");
                continue;
            }

            if (pid == 0) {
                execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);
                perror(cmds[i].cmdargs[0]);
                _exit(127);
            }

            if (bkgrnd) {
                printf("[%ld]\n", (long)pid);
                fflush(stdout);
            } else {
                int status;
                pid_t result;
                do {
                    result = waitpid(pid, &status, 0);
                } while (result < 0 && errno == EINTR);

                if (result < 0)
                    perror("waitpid");
            }
        }
    }

    return 0;
}
