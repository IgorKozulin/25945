#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <sys/wait.h>
#include "shell.h"

char *infile, *outfile, *appfile;
struct command cmds[MAXCMDS];
char bkgrnd;

int main(int argc, char *argv[])
{
    char line[1024], prompt[128];
    int ncmds, got, i, status;
    pid_t pid;

    (void)argc;
    snprintf(prompt, sizeof(prompt), "[%s] ", argv[0]);
    while ((got = promptline(prompt, line, sizeof(line))) > 0) {
        ncmds = parseline(line);
        if (ncmds <= 0)
            continue;
#ifdef DEBUG
        for (i = 0; i < ncmds; i++) {
            for (int j = 0; cmds[i].cmdargs[j] != NULL; j++)
                fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n",
                        i, j, cmds[i].cmdargs[j]);
            fprintf(stderr, "cmds[%d].cmdflag = %o\n", i, (unsigned)cmds[i].cmdflag);
        }
        if (infile)
            fprintf(stderr, "infile = %s\n", infile);
        if (outfile)
            fprintf(stderr, "outfile = %s\n", outfile);
        if (appfile)
            fprintf(stderr, "appfile = %s\n", appfile);
        fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
#endif
        for (i = 0; i < ncmds; i++)
            if (cmds[i].cmdflag)
                break;
        if (i < ncmds || bkgrnd || infile || outfile || appfile) {
            fprintf(stderr, "Pipes, redirection and background mode are not supported\n");
            continue;
        }
        for (i = 0; i < ncmds; i++) {
            pid = fork();
            if (pid == -1) {
                perror("fork");
                break;
            }
            if (pid == 0) {
                execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);
                perror(cmds[i].cmdargs[0]);
                _exit(127);
            }
            while (waitpid(pid, &status, 0) == -1) {
                if (errno == EINTR)
                    continue;
                perror("waitpid");
                return 1;
            }
            if (WIFEXITED(status) && WEXITSTATUS(status) != 0)
                fprintf(stderr, "Command exited with status %d\n", WEXITSTATUS(status));
            else if (WIFSIGNALED(status))
                fprintf(stderr, "Command terminated by signal %d\n", WTERMSIG(status));
        }
    }
    return got < 0 ? 1 : 0;
}
