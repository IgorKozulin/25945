#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include "shell.h"

char *infile, *outfile, *appfile;
struct command cmds[MAXCMDS];
char bkgrnd;

int main(int argc, char *argv[])
{
    char line[1024], prompt[128];
    int ncmds, got;

    (void)argc;
    snprintf(prompt, sizeof(prompt), "[%s] ", argv[0]);
    while ((got = promptline(prompt, line, sizeof(line))) > 0) {
        ncmds = parseline(line);
        if (ncmds <= 0)
            continue;
#ifdef DEBUG
        for (int i = 0; i < ncmds; i++) {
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
    }
    return got < 0 ? 1 : 0;
}
