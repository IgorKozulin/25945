#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>

typedef struct {
    off_t offset;
    size_t length;
} LineInfo;

char *file_map = NULL;
size_t file_size = 0;

LineInfo *table = NULL;
size_t num_lines = 0;

void alarm_handler(int signal_number)
{
    (void)signal_number;

    printf("\n[TIMEOUT] Time is up! Printing full file content...\n");
    fflush(stdout);

    fwrite(file_map, 1, file_size, stdout);
    fflush(stdout);

    _exit(EXIT_SUCCESS);
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    int fd = open(argv[1], O_RDONLY);

    if (fd == -1) {
        perror("open");
        return EXIT_FAILURE;
    }

    struct stat st;

    if (fstat(fd, &st) == -1) {
        perror("fstat");
        close(fd);
        return EXIT_FAILURE;
    }

    file_size = st.st_size;

    if (file_size == 0) {
        printf("File is empty.\n");
        close(fd);
        return EXIT_SUCCESS;
    }

    file_map = mmap(
        NULL,
        file_size,
        PROT_READ,
        MAP_PRIVATE,
        fd,
        0
    );

    if (file_map == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return EXIT_FAILURE;
    }

    close(fd);

    size_t capacity = 0;
    off_t line_start = 0;
    size_t line_length = 0;

    for (size_t i = 0; i < file_size; i++) {

        if (file_map[i] == '\n') {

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
                    munmap(file_map, file_size);
                    return EXIT_FAILURE;
                }

                table = new_table;
                capacity = new_capacity;
            }

            table[num_lines].offset = line_start;
            table[num_lines].length = line_length + 1;
            num_lines++;

            line_start = i + 1;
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
                munmap(file_map, file_size);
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
        printf(
            "Line %zu: Offset = %lld, Length = %zu\n",
            i + 1,
            (long long)table[i].offset,
            table[i].length
        );
    }

    printf("-------------------------\n");

    signal(SIGALRM, alarm_handler);

    while (1) {

        int line_number;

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

        fwrite(
            file_map + line.offset,
            1,
            line.length,
            stdout
        );

        fflush(stdout);
    }

    free(table);

    munmap(file_map, file_size);

    return EXIT_SUCCESS;
}