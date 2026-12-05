#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <sys/wait.h>
#include "shell.h"

/* Global variables (declared extern in shell.h) */
char *infile, *outfile, *appfile;
struct command cmds[MAXCMDS];
char bkgrnd;

int main(int argc, char *argv[]) {
    char line[1024];
    char prompt[50];
    int ncmds;
    int i;

    sprintf(prompt, "[%s] ", argv[0]);

    while (promptline(prompt, line, sizeof(line)) > 0) {
        if ((ncmds = parseline(line)) <= 0)
            continue;

#ifdef DEBUG
        {
            int k, j;
            for (k = 0; k < ncmds; k++) {
                for (j = 0; cmds[k].cmdargs[j] != (char *)NULL; j++)
                    fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n",
                            k, j, cmds[k].cmdargs[j]);
                fprintf(stderr, "cmds[%d].cmdflag = %o\n", k, cmds[k].cmdflag);
            }
            if (infile)  fprintf(stderr, "infile = %s\n", infile);
            if (outfile) fprintf(stderr, "outfile = %s\n", outfile);
            if (appfile) fprintf(stderr, "appfile = %s\n", appfile);
            fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
        }
#endif

        for (i = 0; i < ncmds; i++) {
            pid_t pid = fork();
            if (pid < 0) {
                perror("fork");
                continue;
            }

            if (pid == 0) {
                /* ---- Child process ---- */

                /* Redirect input: only for the first command */
                if (i == 0 && infile != NULL) {
                    int fd = open(infile, O_RDONLY);
                    if (fd == -1) {
                        perror(infile);
                        _exit(1);
                    }
                    if (dup2(fd, STDIN_FILENO) == -1) {
                        perror("dup2 infile");
                        _exit(1);
                    }
                    close(fd);
                }

                /* Redirect output: only for the last command */
                if (i == ncmds - 1) {
                    if (outfile != NULL) {
                        int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                        if (fd == -1) {
                            perror(outfile);
                            _exit(1);
                        }
                        if (dup2(fd, STDOUT_FILENO) == -1) {
                            perror("dup2 outfile");
                            _exit(1);
                        }
                        close(fd);
                    } else if (appfile != NULL) {
                        int fd = open(appfile, O_WRONLY | O_CREAT | O_APPEND, 0644);
                        if (fd == -1) {
                            perror(appfile);
                            _exit(1);
                        }
                        if (dup2(fd, STDOUT_FILENO) == -1) {
                            perror("dup2 appfile");
                            _exit(1);
                        }
                        close(fd);
                    }
                }

                /* Execute the command */
                execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);
                perror(cmds[i].cmdargs[0]);
                _exit(127);
            } else {
                /* ---- Parent process ---- */
                if (bkgrnd) {
                    /* Background: print PID and do not wait */
                    printf("[%d]\n", pid);
                    fflush(stdout);
                } else {
                    int status;
                    if (waitpid(pid, &status, 0) == -1) {
                        perror("waitpid");
                    } else {
                        if (WIFEXITED(status)) {
                            int code = WEXITSTATUS(status);
                            if (code != 0) {
                                fprintf(stderr, "Command exited with status %d\n", code);
                            }
                        } else if (WIFSIGNALED(status)) {
                            fprintf(stderr, "Command terminated by signal %d\n",
                                    WTERMSIG(status));
                        }
                    }
                }
            }
        }
    }

    return 0;
}
