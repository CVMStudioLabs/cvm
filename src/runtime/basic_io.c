/** @file Checked console input for BASIC programs. */
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>

/** Read a whole line. A final unterminated nonempty fixture is valid. */
char *cvm_b_input(char *out, int type) {
  int c, n = 0, digits = 0;
  char *p;
  while ((c = getchar()) != EOF && c != '\n') {
    if (c == '\r')
      continue;
    if (n >= 255 || !c) {
      puts("INPUT: invalid or oversized line");
      exit(1);
    }
    out[n++] = c;
  }
  if (c == EOF && !n) {
    puts("INPUT: end of input");
    exit(1);
  }
  out[n] = 0;
  if (type == 1)
    return out;
  p = out;
  while (isspace(*p))
    p++;
  if (type == 0) {
    errno = 0;
    strtol(out, &p, 10);
    digits = p != out && !errno;
  } else {
    if (*p == '+' || *p == '-')
      p++;
    while (isdigit(*p)) {
      digits++;
      p++;
    }
    if (*p == '.') {
      p++;
      while (isdigit(*p)) {
        digits++;
        p++;
      }
    }
    if (type == 3 && (*p == 'e' || *p == 'E')) {
      p++;
      if (*p == '+' || *p == '-')
        p++;
      if (!isdigit(*p))
        digits = 0;
      while (isdigit(*p))
        p++;
    }
  }
  while (isspace(*p))
    p++;
  if (!digits || *p) {
    puts("INPUT: expected a number");
    exit(1);
  }
  return out;
}
