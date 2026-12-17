#include <ctype.h>
#include <stdio.h>
int main(void) {
  int i;
  for (i = 0; i < 128; i++) {
    if (isprint(i) == iscntrl(i)) return 1;
    if (isgraph(i) != (isalnum(i) || ispunct(i))) return 2;
    if (islower(i) && !isupper(toupper(i))) return 3;
  }
  return !isxdigit('F') || isxdigit('g') || tolower(EOF) != EOF || !isblank('\t');
}
