#ifndef CVM_TIME_H
#define CVM_TIME_H
#include <stddef.h>
#define CLOCKS_PER_SEC 1000
typedef unsigned long time_t;
typedef unsigned long clock_t;
struct tm {
  int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year;
  int tm_wday, tm_yday, tm_isdst;
};
double difftime(time_t, time_t);
time_t time(time_t *);
clock_t clock(void);
struct tm *gmtime(const time_t *);
struct tm *localtime(const time_t *);
time_t mktime(struct tm *);
char *ctime(const time_t *);
char *asctime(const struct tm *);
size_t strftime(char *, size_t, const char *, const struct tm *);
#endif
