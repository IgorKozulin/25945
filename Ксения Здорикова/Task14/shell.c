#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include "shell.h"

char *infile, *outfile, *appfile;
struct command cmds[MAXCMDS];
char bkgrnd;

int main(int argc, char *argv[])
{
    register int i;
    char line[1024];
    int ncmds;
    char prompt[50];
    pid_t pid;
    int status;


    sprintf(prompt, "[%s] ", argv[0]);

    while (promptline(prompt, line, sizeof(line)) > 0) {
        if ((ncmds = parseline(line)) <= 0)
            continue;
#ifdef DEBUG
{
    int i, j;
    for (i = 0; i < ncmds; i++) {
        for (j = 0; cmds[i].cmdargs[j] != (char *) NULL; j++)
            fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n",
                    i, j, cmds[i].cmdargs[j]);
        fprintf(stderr, "cmds[%d].cmdflag = %o\n", i, cmds[i].cmdflag);
    }
    if (infile)  fprintf(stderr, "infile  = %s\n", infile);
    if (outfile) fprintf(stderr, "outfile = %s\n", outfile);
    if (appfile) fprintf(stderr, "appfile = %s\n", appfile);
    fprintf(stderr, "bkgrnd = %d\n", bkgrnd);
}
#endif

        for (i = 0; i < ncmds; i++) {

            pid = fork();
            if (pid < 0) {
                perror("fork");
                exit(1);
            }
            if (pid == 0) {
                execvp(cmds[i].cmdargs[0], cmds[i].cmdargs);
                perror(cmds[i].cmdargs[0]);
                _exit(127);
            } else {
                if (bkgrnd) {
                    printf("[%d]\n", pid);
                    fflush(stdout);
                } else {
                    waitpid(pid, &status, 0);
                }
            }

        }

    }  

    return 0;
}
