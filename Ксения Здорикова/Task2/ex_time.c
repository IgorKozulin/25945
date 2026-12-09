#include <stdio.h>
#include <time.h>
#include <stdlib.h>

int main(void) {
    setenv("TZ", "America/Los_Angeles", 1); //Информация о часовом поясе
    tzset(); //применить настройки
    time_t now; 
    time(&now); //универсальное время
    struct tm *sp = localtime(&now); //локальное время, используя TZ
    if (sp == NULL) {
        perror("localtime");
        return 1;
    }
    printf("%02d/%02d/%04d %02d:%02d %s\n",
           sp->tm_mday,
           sp->tm_mon + 1,
           sp->tm_year + 1900,
           sp->tm_hour,
           sp->tm_min,
           tzname[sp->tm_isdst]); //Нужный формат

    return 0;
}