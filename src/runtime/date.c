#include <stdio.h>
#include <string.h>
#include <time.h>

static char *week[7] = {"Sunday",   "Monday", "Tuesday", "Wednesday",
                        "Thursday", "Friday", "Saturday"};
static char *months[12] = {"January",   "February", "March",    "April",
                           "May",       "June",     "July",     "August",
                           "September", "October",  "November", "December"};

size_t strftime(char *out, size_t size, const char *fmt, const struct tm *t) {
  size_t used = 0;
  char part[64];
  if (!size || (unsigned)t->tm_wday > 6 || (unsigned)t->tm_mon > 11)
    return 0;
  while (*fmt) {
    int n = 0, code = *fmt++;
    if (code != '%') {
      if (used + 1 >= size)
        return 0;
      out[used++] = code;
      continue;
    }
    code = *fmt++;
    switch (code) {
    case '%':
      n = sprintf(part, "%%");
      break;
    case 'a':
      n = sprintf(part, "%.3s", week[t->tm_wday]);
      break;
    case 'A':
      n = sprintf(part, "%s", week[t->tm_wday]);
      break;
    case 'b':
      n = sprintf(part, "%.3s", months[t->tm_mon]);
      break;
    case 'B':
      n = sprintf(part, "%s", months[t->tm_mon]);
      break;
    case 'c':
      n = strftime(part, sizeof part, "%a %b %e %T %Y", t);
      break;
    case 'd':
      n = sprintf(part, "%02d", t->tm_mday);
      break;
    case 'e':
      n = sprintf(part, "%2d", t->tm_mday);
      break;
    case 'F':
      n = strftime(part, sizeof part, "%Y-%m-%d", t);
      break;
    case 'H':
      n = sprintf(part, "%02d", t->tm_hour);
      break;
    case 'I':
      n = sprintf(part, "%02d", (t->tm_hour + 11) % 12 + 1);
      break;
    case 'j':
      n = sprintf(part, "%03d", t->tm_yday + 1);
      break;
    case 'm':
      n = sprintf(part, "%02d", t->tm_mon + 1);
      break;
    case 'M':
      n = sprintf(part, "%02d", t->tm_min);
      break;
    case 'p':
      n = sprintf(part, "%s", t->tm_hour < 12 ? "AM" : "PM");
      break;
    case 'S':
      n = sprintf(part, "%02d", t->tm_sec);
      break;
    case 'T':
    case 'X':
      n = strftime(part, sizeof part, "%H:%M:%S", t);
      break;
    case 'U':
      n = sprintf(part, "%02d", (t->tm_yday + 7 - t->tm_wday) / 7);
      break;
    case 'w':
      n = sprintf(part, "%d", t->tm_wday);
      break;
    case 'W':
      n = sprintf(part, "%02d", (t->tm_yday + 7 - (t->tm_wday + 6) % 7) / 7);
      break;
    case 'x':
      n = strftime(part, sizeof part, "%m/%d/%y", t);
      break;
    case 'y':
      n = sprintf(part, "%02d", t->tm_year % 100);
      break;
    case 'Y':
      n = sprintf(part, "%04d", t->tm_year + 1900);
      break;
    case 'Z':
      n = sprintf(part, "UTC");
      break;
    default:
      return 0;
    }
    if (n <= 0 || (size_t)n >= size - used)
      return 0;
    memcpy(out + used, part, n);
    used += n;
  }
  out[used] = 0;
  return used;
}

char *asctime(const struct tm *t) {
  static char line[32];
  if (!strftime(line, sizeof line, "%c\n", t))
    return NULL;
  return line;
}
char *ctime(const time_t *t) { return asctime(localtime(t)); }
