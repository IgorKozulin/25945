#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include "shell.h"

static char *blankskip(char *s)
{
    while (isspace((unsigned char)*s))
        ++s;
    return s;
}

static int syntax_error(void)
{
    fprintf(stderr, "syntax error\n");
    return -1;
}

/* Based on the supplied parseline.c; pointers refer to the input buffer. */
int parseline(char *line)
{
    int nargs = 0, ncmds = 0, rval = 0;
    char *s = line;
    static const char delim[] = " \t|&<>;\r\n\v\f";

    bkgrnd = 0;
    infile = outfile = appfile = NULL;
    memset(cmds, 0, sizeof(struct command) * MAXCMDS);

    while (*s) {
        s = blankskip(s);
        if (!*s)
            break;

        switch (*s) {
        case '&':
            if (nargs == 0 || *blankskip(s + 1))
                return syntax_error();
            bkgrnd = 1;
            *s++ = '\0';
            break;

        case '<':
        case '>': {
            char op = *s;
            int append = 0;
            char **file;

            *s++ = '\0';
            if (op == '>' && *s == '>') {
                append = 1;
                *s++ = '\0';
            }

            s = blankskip(s);
            if (!*s || strchr("|&<>;", *s))
                return syntax_error();

            if (op == '<') {
                if (ncmds != 0 || infile)
                    return syntax_error();
                file = &infile;
            } else {
                if (outfile || appfile)
                    return syntax_error();
                file = append ? &appfile : &outfile;
            }
            *file = s;
            s += strcspn(s, delim);
            if (isspace((unsigned char)*s))
                *s++ = '\0';
            break;
        }

        case '|':
        case ';': {
            char op = *s;
            if (nargs == 0 || outfile || appfile)
                return syntax_error();
            *s++ = '\0';

            if (op == ';' && !*blankskip(s))
                break;
            if (ncmds + 1 >= MAXCMDS)
                return syntax_error();

            if (op == '|') {
                cmds[ncmds].cmdflag |= OUTPIP;
                cmds[ncmds + 1].cmdflag |= INPIP;
            }
            ++ncmds;
            nargs = 0;
            break;
        }

        default:
            if (nargs >= MAXARGS - 1)
                return syntax_error();

            rval = ncmds + 1;
            cmds[ncmds].cmdargs[nargs++] = s;
            cmds[ncmds].cmdargs[nargs] = NULL;

            s += strcspn(s, delim);
            if (isspace((unsigned char)*s))
                *s++ = '\0';
            break;
        }
    }

    if (nargs == 0 && (ncmds != 0 || infile || outfile || appfile))
        return syntax_error();

    return rval;
}
