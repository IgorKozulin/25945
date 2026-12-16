#include "shell.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static char *blankskip(register char *s) {
  while (isspace((unsigned char)*s) && *s) {
    ++s;
  }
  return s;
}

int parseline(char *line) {
  int nargs, ncmds;
  register char *s;
  char aflg = 0;
  int rval;
  register int i;
  static char delim[] = " \t|&<>;\n";

  bkgrnd = 0;
  nargs = 0;
  ncmds = 0;
  rval = 0;
  s = line;
  infile = NULL;
  outfile = NULL;
  appfile = NULL;
  cmds[0].cmdargs[0] = NULL;
  for (i = 0; i < MAXCMDS; i++) {
    cmds[i].cmdflag = 0;
  }

  while (*s) {
    s = blankskip(s);
    if (!*s) {
      break;
    }

    if (nargs == 0) {
      switch (*s) {
      case '|':
      case '&':
      case ';':
      case '<':
      case '>':
        fprintf(stderr, "syntax error\n");
        return -1;
      }
    }

    switch (*s) {
    case '&':
      ++bkgrnd;
      cmds[ncmds].cmdflag |= BGFLAG;
      *s++ = '\0';
      if (nargs > 0) {
        ++ncmds;
        nargs = 0;
      }
      break;

    case '>':
      if (*(s + 1) == '>') {
        ++aflg;
        *s++ = '\0';
      }
      *s++ = '\0';
      s = blankskip(s);
      if (!*s) {
        fprintf(stderr, "syntax error\n");
        return -1;
      }

      if (aflg) {
        appfile = s;
      } else {
        outfile = s;
      }
      s = strpbrk(s, delim);
      if (isspace((unsigned char)*s)) {
        *s++ = '\0';
      }
      break;

    case '<':
      *s++ = '\0';
      s = blankskip(s);
      if (!*s) {
        fprintf(stderr, "syntax error\n");
        return -1;
      }
      infile = s;
      s = strpbrk(s, delim);
      if (isspace((unsigned char)*s)) {
        *s++ = '\0';
      }
      break;

    case '|':
      if (nargs == 0) {
        fprintf(stderr, "syntax error\n");
        return -1;
      }
      cmds[ncmds++].cmdflag |= OUTPIP;
      cmds[ncmds].cmdflag |= INPIP;
      *s++ = '\0';
      nargs = 0;
      break;

    case ';':
      *s++ = '\0';
      ++ncmds;
      nargs = 0;
      break;

    default:
      if (nargs == 0) {
        rval = ncmds + 1;
      }
      cmds[ncmds].cmdargs[nargs++] = s;
      cmds[ncmds].cmdargs[nargs] = (char *)NULL;
      s = strpbrk(s, delim);
      if (isspace((unsigned char)*s)) {
        *s++ = '\0';
      }
      break;
    }
  }

  if (cmds[ncmds].cmdflag & INPIP) {
    if (nargs == 0) {
      fprintf(stderr, "syntax error\n");
      return -1;
    }
  }

  return rval;
}
