#include "shell.h"
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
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

                if (i == 0 && infile) {
                    int fd = open(infile, O_RDONLY);
                    if (fd < 0 || dup2(fd, STDIN_FILENO) < 0) {
                        perror(infile);
                        _exit(1);
                    }
                    close(fd);
                }

                if (i == ncmds - 1 && (outfile || appfile)) {
                    int flags = O_WRONLY | O_CREAT | (appfile ? O_APPEND : O_TRUNC);
                    const char *path = appfile ? appfile : outfile;
                    int fd = open(path, flags, 0666);
                    if (fd < 0 || dup2(fd, STDOUT_FILENO) < 0) {
                        perror(path);
                        _exit(1);
                    }
                    close(fd);
                }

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
        while (waitpid(-1, NULL, WNOHANG) > 0) { }
    }
    return 0;
}
