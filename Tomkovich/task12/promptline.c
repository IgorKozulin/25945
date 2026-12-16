#include "shell.h"
#include <stdio.h>
#include <string.h>

int promptline(char *prompt, char *line, int size)
{
    fputs(prompt, stdout);
    fflush(stdout);
    if (fgets(line, size, stdin) == NULL) return 0;
    return (int)strlen(line);
}
