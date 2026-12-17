/** @file
 * @brief UTC calendar for 32-bit unsigned Unix seconds.
 */
#include <limits.h>
#include <time.h>

static int year_days(int year) {
  if (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0))
    return 366;
  return 365;
}

static int month_days(int year, int month) {
  static int lengths[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month == 1 && year_days(year) == 366)
    return 29;
  return lengths[month];
}

struct tm *gmtime(const time_t *stamp) {
  static struct tm t;
  int year = 1970, month = 0;
  int days = *stamp / 86400u;
  t.tm_sec = *stamp % 60u;
  t.tm_min = *stamp / 60u % 60u;
  t.tm_hour = *stamp / 3600u % 24u;
  t.tm_wday = (days + 4) % 7;
  while (days >= year_days(year)) {
    days -= year_days(year);
    year++;
  }
  t.tm_year = year - 1900;
  t.tm_yday = days;
  while (days >= month_days(year, month)) {
    days -= month_days(year, month);
    month++;
  }
  t.tm_mon = month;
  t.tm_mday = days + 1;
  t.tm_isdst = 0;
  return &t;
}

struct tm *localtime(const time_t *stamp) { return gmtime(stamp); }

time_t mktime(struct tm *t) {
  int year, month, i, days, seconds;
  time_t stamp;
  if (t->tm_year < 0 || t->tm_year > 300 || t->tm_mon < -1200 ||
      t->tm_mon > 1200 || t->tm_mday < -100000 || t->tm_mday > 100000 ||
      t->tm_hour < -10000 || t->tm_hour > 10000 || t->tm_min < -10000 ||
      t->tm_min > 10000 || t->tm_sec < -10000 || t->tm_sec > 10000)
    return (time_t)-1;
  year = 1900 + t->tm_year + t->tm_mon / 12;
  month = t->tm_mon % 12;
  if (month < 0) {
    month += 12;
    year--;
  }
  days = t->tm_mday - 1;
  for (i = 1970; i < year; i++)
    days += year_days(i);
  for (i = year; i < 1970; i++)
    days -= year_days(i);
  for (i = 0; i < month; i++)
    days += month_days(year, i);
  seconds = t->tm_sec + 60 * (t->tm_min + 60 * t->tm_hour);
  days += seconds / 86400;
  seconds %= 86400;
  if (seconds < 0) {
    seconds += 86400;
    days--;
  }
  if (days < 0 || (unsigned)days > (UINT_MAX - seconds) / 86400u)
    return (time_t)-1;
  stamp = days * 86400u + seconds;
  *t = *gmtime(&stamp);
  return stamp;
}
