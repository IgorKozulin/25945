#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>

void print_uids(const char *label) // вывод реального и эффективного UID
{
    printf("--- %s ---\n", label);
    printf("Real UID      (getuid)  = %d\n", getuid());
    printf("Effective UID (geteuid) = %d\n", geteuid());
}

void try_open(const char *filename, const char *label) // Попытка открыть файл и вывод результата
{
    FILE *f = fopen(filename, "r");
    if (f == NULL) {
        printf("[%s] Ошибка открытия %s: ", label, filename);
        perror("");
    } else {
        printf("[%s] Файл %s успешно открыт!\n", label, filename);
        fclose(f);
    }
}

int main(void)
{
    const char *file = "data.txt";

    print_uids("До сброса привилегий"); // Индетификатор до сброса привилегий

    try_open(file, "До setuid"); // Проверка доступа до сброса привилегий

    printf("\nВызываем setuid(getuid())\n\n"); // Сброс привилегий: euid = ruid
    if (setuid(getuid()) != 0) {
        perror("setuid");
        exit(EXIT_FAILURE);
    }

    print_uids("После сброса привилегий"); // Индетификаторы после сброса привилегий

    try_open(file, "После setuid"); // Повторная проверка доступа

    return 0;
}