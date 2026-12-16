#include "shell.h"
#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <errno.h>

int main(int argc, char *argv[])
{
    char line[1024];
    char prompt[80];
    (void)argc;

    struct sigaction sa = {0};
    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);

    snprintf(prompt, sizeof(prompt), "[%s] ", argv[0]);
    while (promptline(prompt, line, sizeof(line)) > 0) {
        int ncmds = parseline(line);
        if (ncmds <= 0) continue;

        pid_t children[MAXCMDS];
        int count = 0;
        for (int i = 0; i < ncmds; ++i) {
            if (!cmds[i].cmdargs[0]) continue;

            pid_t pid = fork();
            if (pid == -1) {
                perror("fork");
                continue;
            }
            if (pid == 0) {
                struct sigaction child_sa = {0};
                child_sa.sa_handler = SIG_DFL;
                sigaction(SIGINT, &child_sa, NULL);
                execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);
                perror(cmds[i].cmdargs[0]);
                _exit(127);
            }
            children[count++] = pid;
        }
        if (!bkgrnd) {
            for (int i = 0; i < count; ++i) {
                while (waitpid(children[i], NULL, 0) == -1) {
                    if (errno != EINTR) {
                        perror("waitpid");
                        break;
                    }
                }
            }
        }
        else {
            fprintf(stderr, "[background] started\n");
        }

        while (waitpid(-1, NULL, WNOHANG) > 0) { }
    }
    return 0;
}
