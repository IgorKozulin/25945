#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <termios.h>
#include <ctype.h>

#define MAX_LINE   4096
#define WRAP_COL   40
#define UNDO_MAX   256

typedef struct {
    int  pos;
    char ch;
} UndoEntry;

static UndoEntry undo_stack[UNDO_MAX];
static int       undo_top = 0;

static void undo_push(int pos, char ch) {
    if (undo_top < UNDO_MAX) {
        undo_stack[undo_top].pos = pos;
        undo_stack[undo_top].ch  = ch;
        undo_top++;
    }
}

static int undo_pop(char *buf, int *len) {
    if (undo_top == 0) return 0;

    undo_top--;
    int  pos = undo_stack[undo_top].pos;
    char ch  = undo_stack[undo_top].ch;

    if (*len >= MAX_LINE - 1) return 0;

    if (pos > *len) pos = *len;

    memmove(buf + pos + 1, buf + pos, (size_t)(*len - pos));
    buf[pos] = ch;
    (*len)++;
    buf[*len] = '\0';
    return 1;
}

static struct termios orig_termios;

static void disable_raw_mode(void) {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
}

static void enable_raw_mode(void) {
    if (tcgetattr(STDIN_FILENO, &orig_termios) == -1) {
        perror("tcgetattr");
        exit(1);
    }
    atexit(disable_raw_mode);

    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN]  = 1;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) {
        perror("tcsetattr");
        exit(1);
    }
}

static void redraw(const char *buf, int len) {
    printf("\r\033[K");

    int col = 0;
    int i = 0;
    int first_on_line = 1;

    while (i < len) {
        int word_start = i;
        while (i < len && !isspace((unsigned char)buf[i])) i++;
        int word_len = i - word_start;

        if (word_len > 0) {
            if (!first_on_line && col + word_len > WRAP_COL) {
                printf("\n\033[K");
                col = 0;
            }
            fwrite(buf + word_start, 1, (size_t)word_len, stdout);
            col += word_len;
            first_on_line = 0;
        }

        int sp_start = i;
        while (i < len && isspace((unsigned char)buf[i])) i++;
        int sp_len = i - sp_start;
        if (sp_len > 0) {
            fwrite(buf + sp_start, 1, (size_t)sp_len, stdout);
            col += sp_len;
        }
    }

    fflush(stdout);
}

static void erase_word(char *buf, int *len) {
    int i = *len;
    while (i > 0 && isspace((unsigned char)buf[i - 1])) i--;
    while (i > 0 && !isspace((unsigned char)buf[i - 1])) i--;
    *len = i;
    buf[i] = '\0';
}

int main(void) {
    enable_raw_mode();

    unsigned char erase_ch = orig_termios.c_cc[VERASE];
    unsigned char kill_ch  = orig_termios.c_cc[VKILL];

    char buf[MAX_LINE];
    int  len = 0;
    buf[0] = '\0';

    printf("> ");
    fflush(stdout);

    unsigned char c;
    while (read(STDIN_FILENO, &c, 1) == 1) {

        if (c == 4) {
            if (len == 0) {
                printf("\r\033[KExiting...\n");
                fflush(stdout);
                break;
            } else {
                printf("\a");
                fflush(stdout);
                continue;
            }
        }

        if (c == 3) {
            printf("\r\033[KExiting...\n");
            fflush(stdout);
            break;
        }

        if (c == '\n' || c == '\r') {
            printf("\n> ");
            fflush(stdout);
            len = 0;
            buf[0] = '\0';
            undo_top = 0;
            continue;
        }

        if (c == erase_ch || c == 127) {
            if (len > 0) {
                undo_push(len - 1, buf[len - 1]);
                len--;
                buf[len] = '\0';
            }
            redraw(buf, len);
            continue;
        }

        if (c == 26) {
            if (undo_pop(buf, &len)) {
                redraw(buf, len);
            } else {
                printf("\a");
                fflush(stdout);
            }
            continue;
        }

        if (c == kill_ch || c == 21) {
            len = 0;
            buf[0] = '\0';
            undo_top = 0;
            redraw(buf, len);
            continue;
        }

        if (c == 23) {
            erase_word(buf, &len);
            undo_top = 0;
            redraw(buf, len);
            continue;
        }

        if (isprint(c)) {
            if (len < MAX_LINE - 1) {
                buf[len++] = (char)c;
                buf[len] = '\0';
            } else {
                printf("\a");
                fflush(stdout);
            }
            redraw(buf, len);
            continue;
        }

        printf("\a");
        fflush(stdout);
    }

    return 0;
}