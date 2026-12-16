#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <time.h>

#define BUFFER_SIZE 1024

int main(int argc, char *argv[])
{
    int pipefd[2];
    pid_t pid;
    int status;

    // начало
    int show_timer = 0;          /* -t  : вывести время работы в конце */
    int timeout_sec = -1;        /* -tn : через n секунд выключиться */
    int max_uses = -1;           /* -n  : через n использований выключиться */
    int use_count = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-t") == 0) {
            show_timer = 1;
        }
        else if (strcmp(argv[i], "-tn") == 0) {
            if (i + 1 < argc) {
                timeout_sec = atoi(argv[++i]);
                if (timeout_sec <= 0) {
                    fprintf(stderr, "Invalid -tn value\n");
                    return 1;
                }
            } else {
                fprintf(stderr, "Missing value for -tn\n");
                return 1;
            }
        }
        else if (strcmp(argv[i], "-n") == 0) {
            if (i + 1 < argc) {
                max_uses = atoi(argv[++i]);
                if (max_uses <= 0) {
                    fprintf(stderr, "Invalid -n value\n");
                    return 1;
                }
            } else {
                fprintf(stderr, "Missing value for -n\n");
                return 1;
            }
        }
        else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return 1;
        }
    }

    time_t start_time = time(NULL);
    // конец

    if (pipe(pipefd) == -1) {
        perror("pipe");
        return 1;
    }

    if (fflush(NULL) != 0) {
        perror("fflush");
        close(pipefd[0]);
        close(pipefd[1]);
        return 1;
    }

    pid = fork();

    if (pid == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return 1;
    }

    if (pid == 0) {
        close(pipefd[1]);

        printf("[CHILD] Waiting for data from parent...\n");
        fflush(stdout);

        char buffer[BUFFER_SIZE];
        ssize_t bytesRead;

        while (1) {
            bytesRead = read(pipefd[0], buffer, BUFFER_SIZE - 1);

            if (bytesRead == 0) {
                break;
            }

            if (bytesRead == -1) {
                if (errno == EINTR) {
                    continue;
                }

                perror("read");
                close(pipefd[0]);
                _exit(1);
            }

            for (ssize_t i = 0; i < bytesRead; i++) {
                buffer[i] = (char)toupper((unsigned char)buffer[i]);
            }

            buffer[bytesRead] = '\0';

            printf("[CHILD] Received: %s", buffer);
            fflush(stdout);
        }

        close(pipefd[0]);
        fflush(stdout);
        _exit(0);
    }

    close(pipefd[0]);

    printf("[PARENT] Pipe connection established.\n");
    printf("[PARENT] Enter text (empty line or Ctrl+D to exit):\n");

    char input[BUFFER_SIZE];

    while (1) {
        // начало
        if (timeout_sec > 0) {
            time_t now = time(NULL);
            if (difftime(now, start_time) >= timeout_sec) {
                printf("\n[PARENT] Timeout (%d sec) reached. Stopping.\n", timeout_sec);
                break;
            }
        }
        if (max_uses > 0 && use_count >= max_uses) {
            printf("\n[PARENT] Max uses (%d) reached. Stopping.\n", max_uses);
            break;
        }
        // конец

        printf("> ");
        fflush(stdout);

        if (fgets(input, sizeof(input), stdin) == NULL) {
            printf("\n[PARENT] End of input.\n");
            break;
        }

        if (input[0] == '\n') {
            printf("[PARENT] Empty line. Stopping.\n");
            break;
        }

        size_t length = strlen(input);
        size_t sent = 0;

        while (sent < length) {
            ssize_t result = write(pipefd[1],
                                   input + sent,
                                   length - sent);

            if (result == -1) {
                if (errno == EINTR) {
                    continue;
                }

                perror("write");
                break;
            }

            if (result == 0) {
                break;
            }

            sent += (size_t)result;
        }

        if (sent != length) {
            break;
        }

        // начало
        use_count++;
        // конец
    }

    close(pipefd[1]);

    while (waitpid(pid, &status, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            return 1;
        }
    }

    if (WIFEXITED(status)) {
        printf("[PARENT] Child exit code: %d\n",
               WEXITSTATUS(status));
    }
    else if (WIFSIGNALED(status)) {
        printf("[PARENT] Child terminated by signal: %d\n",
               WTERMSIG(status));
    }

    printf("[PARENT] Child finished. Parent exiting.\n");

    // начало
    if (show_timer) {
        time_t end_time = time(NULL);
        double elapsed = difftime(end_time, start_time);
        printf("[PARENT] Total work time: %.2f seconds\n", elapsed);
    }
    // конец

    return 0;
}