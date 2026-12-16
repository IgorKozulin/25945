#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <termios.h>

static volatile sig_atomic_t beep_count = 0;
static struct termios saved_tty;

static void restore_tty(void)
{
    tcsetattr(STDIN_FILENO, TCSANOW, &saved_tty);
}

static void sigint_handler(int sig)
{
    (void)sig;
    beep_count++;
}

static void sigquit_handler(int sig)
{
    (void)sig;
    char buffer[128];
    int n = snprintf(buffer, sizeof(buffer),
                     "\nВсего прозвучало сигналов: %d\n"
                     "Программа завершена по SIGQUIT\n",
                     (int)beep_count);
    if (n > 0)
        write(STDOUT_FILENO, buffer, (size_t)n);
    restore_tty();
    _exit(EXIT_SUCCESS);
}

static void sigalrm_handler(int sig)
{
    (void)sig;
    char buffer[128];
    int n = snprintf(buffer, sizeof(buffer),
                     "Всего прозвучало сигналов: %d\n",
                     (int)beep_count);
    if (n > 0)
        write(STDOUT_FILENO, buffer, (size_t)n);
    restore_tty();
    _exit(EXIT_SUCCESS);
}

int main(void)
{
    if (tcgetattr(STDIN_FILENO, &saved_tty) == 0) {
        struct termios t = saved_tty;
        t.c_lflag &= ~ECHOCTL;
        tcsetattr(STDIN_FILENO, TCSANOW, &t);
    }

    struct sigaction sa_int, sa_quit, sa_alrm;

    sa_int.sa_handler = sigint_handler;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa_int, NULL);

    sa_quit.sa_handler = sigquit_handler;
    sigemptyset(&sa_quit.sa_mask);
    sa_quit.sa_flags = 0;
    sigaction(SIGQUIT, &sa_quit, NULL);

    sa_alrm.sa_handler = sigalrm_handler;
    sigemptyset(&sa_alrm.sa_mask);
    sa_alrm.sa_flags = 0;
    sigaction(SIGALRM, &sa_alrm, NULL);

    printf("Пищалка запущена!\n"
           "Нажмите Ctrl+C — будет звуковой сигнал (счётчик растёт)\n"
           "Нажмите Ctrl+\\ — завершение с подсчётом\n"
           "Ожидаю сигналов...\n");
    fflush(stdout);

    alarm(5);

    while (1)
        pause();

    return 0;
}