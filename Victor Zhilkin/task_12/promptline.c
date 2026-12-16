#include "shell.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int promptline(char *prompt, char *line, int sizline) {
  int n = 0;

  write(STDOUT_FILENO, prompt, strlen(prompt));
  while (1) {
    ssize_t r = read(STDIN_FILENO, line + n, (size_t)(sizline - 1 - n));
    if (r < 0) {
      if (errno == EINTR) {
        /* Прервано сигналом (Ctrl+C): сбрасываем ввод и печатаем приглашение */
        n = 0;
        write(STDOUT_FILENO, prompt, strlen(prompt));
        continue;
      }
      return -1;
    }
    if (r == 0) {
      /* Ctrl+D (EOF) */
      if (n == 0) {
        return 0;
      }
      line[n] = '\0';
      return n;
    }
    n += (int)r;
    line[n] = '\0';
    if (n >= 2 && line[n - 2] == '\\' && line[n - 1] == '\n') {
      line[n - 1] = ' ';
      line[n - 2] = ' ';
      if (n >= sizline - 1) {
        return n;
      }
      continue;
    }
    return n;
  }
}
