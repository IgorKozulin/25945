#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>
#include <string.h>
#include <libgen.h>

void mode_to_string(mode_t mode, char *buf) {
    if (S_ISDIR(mode))       buf[0] = 'd';
    else if (S_ISREG(mode))  buf[0] = '-';
    else if (S_ISLNK(mode))  buf[0] = 'l';
    else if (S_ISCHR(mode))  buf[0] = 'c';
    else if (S_ISBLK(mode))  buf[0] = 'b';
    else if (S_ISFIFO(mode)) buf[0] = 'p';
    else if (S_ISSOCK(mode)) buf[0] = 's';
    else                     buf[0] = '?';

    buf[1] = (mode & S_IRUSR) ? 'r' : '-';
    buf[2] = (mode & S_IWUSR) ? 'w' : '-';
    buf[3] = (mode & S_IXUSR) ? 'x' : '-';

    buf[4] = (mode & S_IRGRP) ? 'r' : '-';
    buf[5] = (mode & S_IWGRP) ? 'w' : '-';
    buf[6] = (mode & S_IXGRP) ? 'x' : '-';

    buf[7] = (mode & S_IROTH) ? 'r' : '-';
    buf[8] = (mode & S_IWOTH) ? 'w' : '-';
    buf[9] = (mode & S_IXOTH) ? 'x' : '-';

    buf[10] = '\0';
}

void format_time(time_t mtime, char *buf, size_t bufsize) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&mtime);
    const double SIX_MONTHS = 6.0 * 30 * 24 * 60 * 60;

    if (difftime(now, mtime) > SIX_MONTHS || difftime(mtime, now) > 60.0)
        strftime(buf, bufsize, "%b %e  %Y", tm_info);
    else
        strftime(buf, bufsize, "%b %e %H:%M", tm_info);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s file...\n", argv[0]);
        return EXIT_FAILURE;
    }

    for (int i = 1; i < argc; i++) {
        struct stat st;

        if (lstat(argv[i], &st) == -1) {
            perror(argv[i]);
            continue;
        }

        char modebuf[11];
        mode_to_string(st.st_mode, modebuf);

        struct passwd *pw = getpwuid(st.st_uid);
        const char *owner = pw ? pw->pw_name : "?";

        struct group *gr = getgrgid(st.st_gid);
        const char *group = gr ? gr->gr_name : "?";

        char sizebuf[32];
        snprintf(sizebuf, sizeof(sizebuf), "%lld", (long long)st.st_size);
        char timebuf[64];
        format_time(st.st_mtime, timebuf, sizeof(timebuf));

        char pathcopy[4096];
        strncpy(pathcopy, argv[i], sizeof(pathcopy) - 1);
        pathcopy[sizeof(pathcopy) - 1] = '\0';
        const char *name = basename(pathcopy);

        printf("%-10s %4ld %-8s %-8s %8s %s %s\n",
               modebuf,
               (long)st.st_nlink,
               owner,
               group,
               sizebuf,
               timebuf,
               name);
    }

    return EXIT_SUCCESS;
}