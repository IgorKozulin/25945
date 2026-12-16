#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <sys/wait.h>

#define BUF_SIZE 1024

static void to_upper(char *buf, ssize_t len) {
    for (ssize_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)buf[i];

        if (c < 0x80) {
            buf[i] = (char)toupper(c);
        } else if (c == 0xD0 && i + 1 < len) {
            unsigned char c2 = (unsigned char)buf[i + 1];
            if (c2 >= 0xB0 && c2 <= 0xBF) {
                buf[i + 1] = (char)(c2 - 0x20);
            }
            i++;
        } else if (c == 0xD1 && i + 1 < len) {
            unsigned char c2 = (unsigned char)buf[i + 1];
            if (c2 >= 0x80 && c2 <= 0x8F) {
                buf[i] = (char)0xD0;
                buf[i + 1] = (char)(c2 + 0x20);
            } else if (c2 == 0x91) {
                buf[i] = (char)0xD0;
                buf[i + 1] = (char)0x81;
            }
            i++;
        }
    }
}

int main(void) {
    int pipefd[2];
    pid_t pid;

    if (pipe(pipefd) == -1) {
        perror("pipe");
        exit(EXIT_FAILURE);
    }

    pid = fork();
    if (pid == -1) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        close(pipefd[1]);
        char buffer[BUF_SIZE];
        ssize_t n;
        printf("[CHILD] Процесс запущен, жду данные из канала...\n");
        fflush(stdout);

        while ((n = read(pipefd[0], buffer, sizeof(buffer) - 1)) > 0) {
            buffer[n] = '\0';
            ssize_t j = 0;
            ssize_t i = 0;
            while (i < n) {
                unsigned char c = (unsigned char)buffer[i];

                if (c == 0x1B) {
                    i++;
                    if (i < n && buffer[i] == '[') {
                        i++;
                        while (i < n && (buffer[i] < '@' || buffer[i] > '~')) i++;
                        if (i < n) i++;
                    } else if (i < n && buffer[i] == 'O') {
                        i += 2;
                    }
                    continue;

                } else if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
                    buffer[j++] = (char)c;
                    i++;

                } else if ((c == 0xD0 || c == 0xD1) && i + 1 < n &&
                           (unsigned char)buffer[i + 1] >= 0x80 &&
                           (unsigned char)buffer[i + 1] <= 0xBF) {
                    buffer[j++] = buffer[i++];
                    buffer[j++] = buffer[i++];

                } else {
                    i++;
                }
            }
            buffer[j] = '\0';
            to_upper(buffer, j);
            printf("[CHILD] Принято и переведено в верхний регистр: %s\n", buffer);
            fflush(stdout);
        }

        close(pipefd[0]);
        exit(EXIT_SUCCESS);
    } else {
        close(pipefd[0]);
        printf("[PARENT] Канал создан, связь установлена.\n");
        printf("[PARENT] Вводите строки; пустая строка или Ctrl+D - конец ввода:\n");

        char input[BUF_SIZE];
        while (1) {
            printf("> ");
            fflush(stdout);

            if (fgets(input, sizeof(input), stdin) == NULL) {
                break;
            }

            if (input[0] == '\n' || input[0] == '\0') {
                printf("[PARENT] Пустая строка получена, ввод завершён.\n");
                break;
            }

            write(pipefd[1], input, strlen(input));
        }

        close(pipefd[1]);
        wait(NULL);
        printf("[PARENT] Дочерний процесс завершился, родитель выходит.\n");
    }

    return 0;
}