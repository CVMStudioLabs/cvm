#include <time.h>
#include <string.h>
int main(void) {
  time_t epoch = 0, leap = 951782400u, now;
  struct tm *t = gmtime(&leap);
  char s[64];
  if (!strftime(s, sizeof s, "%F %T %a %j %Z", t)) return 1;
  if (strcmp(s, "2000-02-29 00:00:00 Tue 060 UTC")) return 2;
  if (mktime(t) != leap || strftime(s, 4, "%Y", t)) return 3;
  t->tm_mday++;
  if (mktime(t) != leap + 86400u || t->tm_mon != 2) return 4;
  if (strcmp(ctime(&epoch), "Thu Jan  1 00:00:00 1970\n")) return 5;
  if (clock() == (clock_t)-1 || time(&now) == (time_t)-1) return 6;
  return now < leap;
}
