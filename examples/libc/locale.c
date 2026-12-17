#include <locale.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
  wchar_t wide[4];
  char text[4];
  if (strcmp(setlocale(LC_ALL, NULL), "C") || setlocale(LC_TIME, "other")) return 1;
  if (strcmp(localeconv()->decimal_point, ".")) return 2;
  if (mbstowcs(wide, "abc", 4) != 3 || wcstombs(text, wide, 4) != 3) return 3;
  return strcmp(text, "abc") || wctomb(text, 256) != -1;
}
