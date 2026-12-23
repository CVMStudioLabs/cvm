/** @file Bounded line input for BASIC programs. */
#include <stdio.h>
/** Consume a complete console line, retaining its first 255 bytes. */
char *cvm_b_input(char *out) {
  int c, n = 0;
  while ((c = getchar()) != EOF && c != '\n')
    if (c != '\r' && n < 255)
      out[n++] = c;
  out[n] = 0;
  return out;
}
