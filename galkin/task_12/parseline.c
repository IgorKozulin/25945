#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include "shell.h"

static char *blankskip(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    return s;
}

int parseline(char *line)
{
    int nargs = 0, ncmds = 0, rval = 0, i, aflg;
    char *s = line, *end;
    static char delim[] = " \t|&<>;\n";

    bkgrnd = 0;
    infile = outfile = appfile = NULL;
    for (i = 0; i < MAXCMDS; i++) {
        cmds[i].cmdflag = 0;
        cmds[i].cmdargs[0] = NULL;
    }
    while (*s) {
        s = blankskip(s);
        if (!*s)
            break;
        switch (*s) {
        case '&':
            bkgrnd = 1;
            *s++ = '\0';
            break;
        case '>':
            aflg = 0;
            if (*(s + 1) == '>') {
                aflg = 1;
                *s++ = '\0';
            }
            *s++ = '\0';
            s = blankskip(s);
            if (!*s || strchr("|&<>;", *s))
                goto syntax_error;
            if (aflg)
                appfile = s;
            else
                outfile = s;
            end = strpbrk(s, delim);
            s = end ? end : s + strlen(s);
            if (isspace((unsigned char)*s))
                *s++ = '\0';
            break;
        case '<':
            *s++ = '\0';
            s = blankskip(s);
            if (!*s || strchr("|&<>;", *s))
                goto syntax_error;
            infile = s;
            end = strpbrk(s, delim);
            s = end ? end : s + strlen(s);
            if (isspace((unsigned char)*s))
                *s++ = '\0';
            break;
        case '|':
            if (nargs == 0 || ncmds + 1 >= MAXCMDS)
                goto syntax_error;
            cmds[ncmds++].cmdflag |= OUTPIP;
            cmds[ncmds].cmdflag |= INPIP;
            *s++ = '\0';
            nargs = 0;
            break;
        case ';':
            if (nargs == 0)
                goto syntax_error;
            *s++ = '\0';
            ncmds++;
            nargs = 0;
            break;
        default:
            if (ncmds >= MAXCMDS || nargs >= MAXARGS - 1)
                goto syntax_error;
            if (nargs == 0)
                rval = ncmds + 1;
            cmds[ncmds].cmdargs[nargs++] = s;
            cmds[ncmds].cmdargs[nargs] = NULL;
            end = strpbrk(s, delim);
            s = end ? end : s + strlen(s);
            if (isspace((unsigned char)*s))
                *s++ = '\0';
            break;
        }
    }
    if (ncmds > 0 && (cmds[ncmds - 1].cmdflag & OUTPIP) && nargs == 0)
        goto syntax_error;
    return rval;

syntax_error:
    fprintf(stderr, "syntax error\n");
    return -1;
}
