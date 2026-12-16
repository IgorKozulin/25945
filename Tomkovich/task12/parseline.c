#include "shell.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

struct command cmds[MAXCMDS];
char *infile, *outfile, *appfile;
char bkgrnd;

int parseline(char *line)
{
    int n = 0, argc = 0, count = 0;
    char *p = line;
    infile = outfile = appfile = NULL;
    bkgrnd = 0;
    memset(cmds, 0, sizeof(cmds));
    while (*p) {
        while (isspace((unsigned char)*p)) ++p;
        if (!*p) break;
        if (*p == ';' || *p == '&' || *p == '|') {
            char op = *p++;
            if (op == '&') bkgrnd = 1;
            if (op == '|' && n < MAXCMDS) {
                cmds[n].cmdflag |= OUTPIP;
                cmds[n+1].cmdflag |= INPIP;
            }
            if (argc) {
                cmds[n].cmdargs[argc] = NULL;
                ++count;
                ++n;
                argc = 0;
            }
            continue;
        }
        if (*p == '<' || *p == '>') {
            char op = *p++;
            int append = (op == '>' && *p == '>');
            if (append) ++p;
            while (isspace((unsigned char)*p)) ++p;
            if (!*p) {
                fprintf(stderr, "syntax error\n");
                return -1;
            }
            char *name = p;
            while (*p && !isspace((unsigned char)*p) && *p != ';' && *p != '&' && *p != '|') ++p;
            if (*p) *p++ = '\0';
            if (op == '<') infile = name;
            else if (append) appfile = name;
            else outfile = name;
            continue;
        }
        if (n >= MAXCMDS || argc >= MAXARGS - 1) {
            fprintf(stderr, "too many arguments\n");
            return -1;
        }
        cmds[n].cmdargs[argc++] = p;
        while (*p && !isspace((unsigned char)*p) && !strchr(";&|<>", *p)) ++p;
        if (*p) *p++ = '\0';
    }
    if (argc) {
        cmds[n].cmdargs[argc] = NULL;
        ++count;
    }
    return count;
}