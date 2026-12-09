#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <sys/resource.h>
#include <sys/types.h>

extern char **environ;

typedef struct {
    int   opt;
    char *arg;
} OptEntry;

static void print_ids(void)
{
    printf("UID: real=%d, effective=%d\n", getuid(), geteuid());
    printf("GID: real=%d, effective=%d\n", getgid(), getegid());
}

static void print_proc_ids(void)
{
    printf("PID  = %d\n", getpid());
    printf("PPID = %d\n", getppid());
    printf("PGID = %d\n", getpgrp());
}

static void become_group_leader(void)
{
    if (setpgid(0, 0) == -1) {
        perror("setpgid");
    } else {
        printf("Process became group leader. New PGID = %d\n", getpgrp());
    }
}

static void print_ulimit(void)
{
    struct rlimit rl;
    if (getrlimit(RLIMIT_NOFILE, &rl) == -1) {
        perror("getrlimit(RLIMIT_NOFILE)");
        return;
    }
    printf("ulimit (RLIMIT_NOFILE): soft=%ld, hard=%ld\n",
           (long)rl.rlim_cur, (long)rl.rlim_max);
}

static void change_ulimit(const char *arg)
{
    char *end;
    errno = 0;
    long val = strtol(arg, &end, 10);
    if (errno != 0 || *end != '\0' || val < 0) {
        fprintf(stderr, "Invalid value for -U: '%s'\n", arg);
        return;
    }

    struct rlimit rl;
    if (getrlimit(RLIMIT_NOFILE, &rl) == -1) {
        perror("getrlimit(RLIMIT_NOFILE)");
        return;
    }
    rl.rlim_cur = (rlim_t)val;
    if (setrlimit(RLIMIT_NOFILE, &rl) == -1) {
        perror("setrlimit(RLIMIT_NOFILE)");
    } else {
        printf("ulimit changed to %ld\n", val);
    }
}

static void print_core_size(void)
{
    struct rlimit rl;
    if (getrlimit(RLIMIT_CORE, &rl) == -1) {
        perror("getrlimit(RLIMIT_CORE)");
        return;
    }
    printf("Core file size: soft=%ld bytes, hard=%ld bytes\n",
           (long)rl.rlim_cur, (long)rl.rlim_max);
}

static void change_core_size(const char *arg)
{
    char *end;
    errno = 0;
    long val = strtol(arg, &end, 10);
    if (errno != 0 || *end != '\0' || val < 0) {
        fprintf(stderr, "Invalid value for -C: '%s'\n", arg);
        return;
    }

    struct rlimit rl;
    if (getrlimit(RLIMIT_CORE, &rl) == -1) {
        perror("getrlimit(RLIMIT_CORE)");
        return;
    }
    rl.rlim_cur = (rlim_t)val;
    if (setrlimit(RLIMIT_CORE, &rl) == -1) {
        perror("setrlimit(RLIMIT_CORE)");
    } else {
        printf("Core file size changed to %ld bytes\n", val);
    }
}

static void print_cwd(void)
{
    char buf[PATH_MAX];
    if (getcwd(buf, sizeof(buf)) == NULL) {
        perror("getcwd");
    } else {
        printf("Current working directory: %s\n", buf);
    }
}

static void print_environ(void)
{
    for (char **env = environ; *env != NULL; env++) {
        printf("%s\n", *env);
    }
}

static void set_environ(const char *arg)
{
    if (strchr(arg, '=') == NULL) {
        fprintf(stderr, "Invalid format for -V: '%s' (expected NAME=VALUE)\n", arg);
        return;
    }
    char *dup = strdup(arg);
    if (dup == NULL) {
        perror("strdup");
        return;
    }
    if (putenv(dup) != 0) {
        perror("putenv");
        free(dup);
    } else {
        printf("Environment variable set: %s\n", arg);
    }
}

static void execute_option(const OptEntry *e)
{
    switch (e->opt) {
        case 'i': print_ids();                       break; // UID/GID
        case 's': become_group_leader();             break; // лидер группы
        case 'p': print_proc_ids();                  break; // PID/PPID/PGID
        case 'u': print_ulimit();                    break; // Показать ulimit
        case 'U': change_ulimit(e->arg);             break; // Изменить ulimit
        case 'c': print_core_size();                 break; // Показать core size
        case 'C': change_core_size(e->arg);          break; // Изменить core size
        case 'd': print_cwd();                       break; // Текущая директория
        case 'v': print_environ();                   break; // Переменные среды
        case 'V': set_environ(e->arg);               break; // Установить переменную
        default:
            fprintf(stderr, "Unknown option: %c\n", e->opt);
    }
}

int main(int argc, char *argv[])
{
    const char *optstring = "ispuU:cC:dvV:";
    int c;

    size_t cap = 16, n = 0;
    OptEntry *entries = malloc(cap * sizeof(OptEntry));
    if (!entries) {
        perror("malloc");
        return 1;
    }

    opterr = 0;

    while ((c = getopt(argc, argv, optstring)) != -1) {
        if (c == '?') {
            if (optopt)
                fprintf(stderr, "Invalid option: -%c\n", optopt);
            else
                fprintf(stderr, "Invalid option: %s\n", argv[optind - 1]);
            continue;
        }
        if (c == ':') {
            fprintf(stderr, "Option -%c requires an argument\n", optopt);
            continue;
        }

        if (n == cap) {
            cap *= 2;
            OptEntry *tmp = realloc(entries, cap * sizeof(OptEntry));
            if (!tmp) {
                perror("realloc");
                free(entries);
                return 1;
            }
            entries = tmp;
        }

        entries[n].opt = c;
        entries[n].arg = optarg ? strdup(optarg) : NULL;
        n++;
    }

    for (size_t i = n; i > 0; i--) {
        execute_option(&entries[i - 1]);
    }

    for (size_t i = 0; i < n; i++)
        free(entries[i].arg);
    free(entries);

    return 0;
}