#include <limits.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>

char *setlocale(int category, const char *name) {
  if (category < LC_ALL || category > LC_TIME)
    return NULL;
  if (!name || !*name || !strcmp(name, "C"))
    return "C";
  return NULL;
}

struct lconv *localeconv(void) {
  static struct lconv c;
  c.decimal_point = ".";
  c.thousands_sep = c.grouping = c.int_curr_symbol = c.currency_symbol = "";
  c.mon_decimal_point = c.mon_thousands_sep = c.mon_grouping = "";
  c.positive_sign = c.negative_sign = "";
  c.int_frac_digits = c.frac_digits = c.p_cs_precedes = c.p_sep_by_space =
      CHAR_MAX;
  c.n_cs_precedes = c.n_sep_by_space = c.p_sign_posn = c.n_sign_posn = CHAR_MAX;
  return &c;
}

int mbtowc(wchar_t *dest, const char *s, size_t n) {
  if (!s)
    return 0;
  if (!n)
    return -1;
  if (dest)
    *dest = (unsigned char)*s;
  return *s != 0;
}
int mblen(const char *s, size_t n) { return mbtowc(NULL, s, n); }
int wctomb(char *s, wchar_t c) {
  if (!s)
    return 0;
  if ((unsigned)c > UCHAR_MAX)
    return -1;
  *s = c;
  return 1;
}
size_t mbstowcs(wchar_t *dest, const char *s, size_t n) {
  size_t i = 0;
  while (!dest || i < n) {
    if (dest)
      dest[i] = (unsigned char)s[i];
    if (!s[i])
      break;
    i++;
  }
  return i;
}
size_t wcstombs(char *dest, const wchar_t *s, size_t n) {
  size_t i = 0;
  while (!dest || i < n) {
    if ((unsigned)s[i] > UCHAR_MAX)
      return (size_t)-1;
    if (dest)
      dest[i] = s[i];
    if (!s[i])
      break;
    i++;
  }
  return i;
}
