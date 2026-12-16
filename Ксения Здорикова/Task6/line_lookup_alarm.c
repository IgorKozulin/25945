#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>

typedef struct {
    off_t offset;
    size_t length;
} LineInfo;

int fd;
LineInfo *table = NULL;
size_t num_lines = 0;

volatile sig_atomic_t timeout_stage = 0;

void alarm_handler(int signal_number)
{
    (void)signal_number;

    if (timeout_stage == 0) {
        printf("\nВы уверены что хотите завершить?\n");
        fflush(stdout);

        timeout_stage = 1;

        alarm(5);
    }
    else {
        char buffer[1024];
        ssize_t bytes_read;

        printf("\n[TIMEOUT] Время ожидания истекло! "
               "Вывод всего файла:\n");
        fflush(stdout);

        if (lseek(fd, 0, SEEK_SET) == (off_t)-1) {
            _exit(EXIT_FAILURE);
        }

        while ((bytes_read = read(fd, buffer, sizeof(buffer))) > 0) {
            write(STDOUT_FILENO, buffer, bytes_read);
        }

        _exit(EXIT_SUCCESS);
    }
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    fd = open(argv[1], O_RDONLY);

    if (fd == -1) {
        perror("open");
        return EXIT_FAILURE;
    }

    size_t capacity = 0;
    char ch;

    off_t line_start = 0;
    size_t line_length = 0;

    while (read(fd, &ch, 1) == 1) {
        if (ch == '\n') {

            if (num_lines == capacity) {
                size_t new_capacity;

                if (capacity == 0) {
                    new_capacity = 10;
                } else {
                    new_capacity = capacity * 2;
                }

                LineInfo *new_table =
                    realloc(table, new_capacity * sizeof(LineInfo));

                if (new_table == NULL) {
                    perror("realloc");
                    free(table);
                    close(fd);
                    return EXIT_FAILURE;
                }

                table = new_table;
                capacity = new_capacity;
            }

            table[num_lines].offset = line_start;
            table[num_lines].length = line_length + 1;
            num_lines++;

            line_start = lseek(fd, 0L, SEEK_CUR);
            line_length = 0;

        } else {
            line_length++;
        }
    }

    if (line_length > 0) {

        if (num_lines == capacity) {
            size_t new_capacity;

            if (capacity == 0) {
                new_capacity = 10;
            } else {
                new_capacity = capacity * 2;
            }

            LineInfo *new_table =
                realloc(table, new_capacity * sizeof(LineInfo));

            if (new_table == NULL) {
                perror("realloc");
                free(table);
                close(fd);
                return EXIT_FAILURE;
            }

            table = new_table;
            capacity = new_capacity;
        }

        table[num_lines].offset = line_start;
        table[num_lines].length = line_length;
        num_lines++;
    }

    printf("--- Debug: Line Table ---\n");

    for (size_t i = 0; i < num_lines; i++) {
        printf("Line %zu: Offset = %lld, Length = %zu\n",
               i + 1,
               (long long)table[i].offset,
               table[i].length);
    }

    printf("-------------------------\n");

    signal(SIGALRM, alarm_handler);

    while (1) {
        int line_number;

        timeout_stage = 0;

        printf("Enter line number (0 to quit, 5 sec timeout): ");
        fflush(stdout);

        alarm(5);

        int result = scanf("%d", &line_number);

        alarm(0);

        if (result != 1) {
            int c;

            while ((c = getchar()) != '\n' && c != EOF) {
            }

            printf("Please enter a number.\n");
            continue;
        }

        if (line_number == 0) {
            break;
        }

        if (line_number < 1 ||
            (size_t)line_number > num_lines) {

            printf("Invalid line number.\n");
            continue;
        }

        LineInfo line = table[line_number - 1];

        if (lseek(fd, line.offset, SEEK_SET) == (off_t)-1) {
            perror("lseek");
            break;
        }

        char *buffer = malloc(line.length + 1);

        if (buffer == NULL) {
            perror("malloc");
            break;
        }

        ssize_t bytes_read = read(fd, buffer, line.length);

        if (bytes_read == -1) {
            perror("read");
            free(buffer);
            break;
        }

        buffer[bytes_read] = '\0';

        printf("%s", buffer);

        free(buffer);
    }

    free(table);
    close(fd);

    return EXIT_SUCCESS;
}