#include <ctype.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define MAX_LENGTH 40
#define CTRL_D 4
#define CTRL_W 23
#define ESCAPE 27

static void print_char(char c)
{
    write(STDOUT_FILENO, &c, 1);
}

static void move_left(size_t count)
{
    while (count > 0) {
        write(STDOUT_FILENO, "\033[D", 3);
        count--;
    }
}

static void move_right(size_t count)
{
    while (count > 0) {
        write(STDOUT_FILENO, "\033[C", 3);
        count--;
    }
}

static void redraw_tail(const char *line, size_t length, size_t from,
                        size_t cursor, size_t erased)
{
    size_t tail_length = length - from;
    size_t i;

    write(STDOUT_FILENO, line + from, tail_length);

    for (i = 0; i < erased; i++) {
        print_char(' ');
    }

    move_left(length + erased - cursor);
}

int main(void)
{
    struct termios old_settings;
    struct termios new_settings;
    char line[MAX_LENGTH];
    size_t length = 0;
    size_t cursor = 0;
    int edit_mode = 0;
    unsigned char c;

    tcgetattr(STDIN_FILENO, &old_settings);

    new_settings = old_settings;
    new_settings.c_lflag &= (tcflag_t)~(ICANON | ECHO);
    new_settings.c_cc[VMIN] = 1;
    new_settings.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &new_settings);

    while (read(STDIN_FILENO, &c, 1) == 1) {
        if (c == ESCAPE) {
            unsigned char first;
            unsigned char second;
            unsigned char third;

            if (read(STDIN_FILENO, &first, 1) != 1 || first != '[' ||
                read(STDIN_FILENO, &second, 1) != 1) {
                print_char('\a');
                continue;
            }

            if (second == '2' &&
                read(STDIN_FILENO, &third, 1) == 1 && third == '~') {
                edit_mode = !edit_mode;
                if (!edit_mode) {
                    move_right(length - cursor);
                    cursor = length;
                }
                continue;
            }

            if (edit_mode && second == 'D' && cursor > 0) {
                move_left(1);
                cursor--;
                continue;
            }

            if (edit_mode && second == 'C' && cursor < length) {
                move_right(1);
                cursor++;
                continue;
            }

            if (edit_mode && second == '3' &&
                read(STDIN_FILENO, &third, 1) == 1 && third == '~') {
                if (cursor < length) {
                    memmove(line + cursor, line + cursor + 1,
                            length - cursor - 1);
                    length--;
                    redraw_tail(line, length, cursor, cursor, 1);
                }
                continue;
            }

            print_char('\a');
            continue;
        }

        if (c == CTRL_D && length == 0) {
            break;
        }

        if (c == old_settings.c_cc[VERASE]) {
            if (cursor > 0) {
                size_t position = cursor - 1;

                memmove(line + position, line + cursor, length - cursor);
                length--;
                cursor--;
                move_left(1);
                redraw_tail(line, length, position, cursor, 1);
            }
            continue;
        }

        if (c == old_settings.c_cc[VKILL]) {
            move_left(cursor);
            for (size_t i = 0; i < length; i++) {
                print_char(' ');
            }
            move_left(length);
            length = 0;
            cursor = 0;
            continue;
        }

        if (c == CTRL_W) {
            size_t word_start = cursor;
            size_t removed;

            while (word_start > 0 && line[word_start - 1] == ' ') {
                word_start--;
            }
            while (word_start > 0 && line[word_start - 1] != ' ') {
                word_start--;
            }

            removed = cursor - word_start;
            if (removed > 0) {
                memmove(line + word_start, line + cursor, length - cursor);
                length -= removed;
                cursor = word_start;
                move_left(removed);
                redraw_tail(line, length, word_start, cursor, removed);
            }
            continue;
        }

        if (c == '\n') {
            move_right(length - cursor);
            print_char('\n');
            length = 0;
            cursor = 0;
            edit_mode = 0;
            continue;
        }

        if (!isprint(c)) {
            print_char('\a');
            continue;
        }

        if (edit_mode && cursor < length) {
            if (length == MAX_LENGTH) {
                print_char('\a');
                continue;
            }

            memmove(line + cursor + 1, line + cursor, length - cursor);
            line[cursor] = (char)c;
            length++;
            cursor++;
            redraw_tail(line, length, cursor - 1, cursor, 0);
            continue;
        }

        if (length == MAX_LENGTH) {
            size_t word_start = length;

            while (word_start > 0 && line[word_start - 1] != ' ') {
                word_start--;
            }

            if (c != ' ' && word_start > 0) {
                size_t word_length = length - word_start;
                size_t i;

                for (i = 0; i < word_length; i++) {
                    move_left(1);
                    print_char(' ');
                    move_left(1);
                }

                print_char('\n');
                memmove(line, line + word_start, word_length);
                length = word_length;
                cursor = length;
                write(STDOUT_FILENO, line, length);
            } else {
                print_char('\n');
                length = 0;
                cursor = 0;
            }
        }

        line[length++] = (char)c;
        cursor = length;
        print_char((char)c);
    }

    tcsetattr(STDIN_FILENO, TCSAFLUSH, &old_settings);
    return 0;
}
