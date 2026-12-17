#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>

static int value(int c) {
  if (isdigit(c))
    return c - '0';
  if (isalpha(c))
    return tolower(c) - 'a' + 10;
  return 36;
}

static unsigned convert(const char *s, char **end, int base, int sign) {
  unsigned result = 0, limit = UINT_MAX;
  int overflow = 0, negative, digit;
  const char *first;
  if (end)
    *end = (char *)s;
  if (base && (base < 2 || base > 36)) {
    errno = EINVAL;
    return 0;
  }
  while (isspace(*s))
    s++;
  negative = *s == '-';
  if (*s == '+' || negative)
    s++;
  if ((!base || base == 16) && *s == '0' && tolower(s[1]) == 'x' &&
      value(s[2]) < 16) {
    base = 16;
    s += 2;
  }
  if (!base)
    base = *s == '0' ? 8 : 10;
  if (sign)
    limit = negative ? 2147483648u : 2147483647u;
  first = s;
  while ((digit = value(*s)) < base) {
    if (result > (limit - digit) / base)
      overflow = 1;
    else
      result = result * base + digit;
    s++;
  }
  if (end && s != first)
    *end = (char *)s;
  if (overflow) {
    errno = ERANGE;
    if (!sign)
      return UINT_MAX;
    result = limit;
  }
  return negative ? 0u - result : result;
}

long strtol(const char *s, char **end, int base) {
  return convert(s, end, base, 1);
}
unsigned long strtoul(const char *s, char **end, int base) {
  return convert(s, end, base, 0);
}
int atoi(const char *s) { return strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }
