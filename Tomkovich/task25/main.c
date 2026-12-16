#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <string.h>
#include <ctype.h>
#include <sys/wait.h>

#define BUFFER_SIZE 1024

int main(void)
{
    sigset_t signalSet;
    unsigned long long count = 0;
    int pipefd[2];
    pid_t child_pid;

    if (sigemptyset(&signalSet) == -1) {
        perror("sigemptyset");
        return 1;
    }

    if (sigaddset(&signalSet, SIGINT) == -1 ||
        sigaddset(&signalSet, SIGQUIT) == -1) {
        perror("sigaddset");
        return 1;
    }

    if (sigprocmask(SIG_BLOCK, &signalSet, NULL) == -1) {
        perror("sigprocmask");
        return 1;
    }

    // начало
    /* Создаём канал для передачи данных дочернему процессу */
    if (pipe(pipefd) == -1) {
        perror("pipe");
        return 1;
    }

    child_pid = fork();

    if (child_pid == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return 1;
    }

    if (child_pid == 0) {
        /* Дочерний процесс: читает текст из канала и переводит в нижний регистр */
        close(pipefd[1]);

        char buffer[BUFFER_SIZE];
        ssize_t bytesRead;

        while ((bytesRead = read(pipefd[0], buffer, BUFFER_SIZE - 1)) > 0) {
            for (ssize_t i = 0; i < bytesRead; i++) {
                buffer[i] = (char)tolower((unsigned char)buffer[i]);
            }
            buffer[bytesRead] = '\0';
            printf("[CHILD] Lowercase: %s", buffer);
            fflush(stdout);
        }

        close(pipefd[0]);
        _exit(0);
    }

    close(pipefd[0]);
    // конец

    printf("[PROCESS] PID: %ld\n", (long)getpid());
    printf("[PROCESS] Ctrl+C - beep, Ctrl+\\ - exit\n");
    printf("[PROCESS] Enter text to convert to lowercase:\n");
    fflush(stdout);

    while (1) {
        int signalNumber = sigwaitinfo(&signalSet, NULL);

        if (signalNumber == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("sigwaitinfo");
            return 1;
        }

        if (signalNumber == SIGINT) {
            putchar('\a');
            fflush(stdout);
            count++;
        }
        else if (signalNumber == SIGQUIT) {
            printf("\n[PROCESS] Beep count: %llu\n", count);
            printf("[PROCESS] Exiting...\n");
            break;
        }
    }

    // начало
    close(pipefd[1]);
    waitpid(child_pid, NULL, 0);
    // конец

    return 0;
}