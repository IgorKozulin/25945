#include "shell.h"
#include <stdio.h>

int main(int argc, char **argv)
{
    char line[1024], prompt[80];
    (void)argc;
    snprintf(prompt, sizeof(prompt), "[%s] ", argv[0]);
    while (promptline(prompt, line, sizeof(line)) > 0) {
        int ncmds = parseline(line);
        if (ncmds <= 0) continue;
#ifdef DEBUG
        for (int i = 0; i < ncmds; ++i) {
            for (int j = 0; cmds[i].cmdargs[j]; ++j)
                fprintf(stderr, "cmd[%d].cmdargs[%d] = %s\n", i, j, cmds[i].cmdargs[j]);
            fprintf(stderr, "cmds[%d].cmdflag = %o\n", i, cmds[i].cmdflag);
        }
#endif
    }
    return 0;
}
