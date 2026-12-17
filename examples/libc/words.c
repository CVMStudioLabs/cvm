/* Count lines, words and bytes from the desktop console. */
#include <ctype.h>
#include <stdio.h>
int main(void) {
  int c, in_word = 0;
  unsigned lines = 0, words = 0, bytes = 0;
  while ((c = fgetc(stdin)) != EOF) {
    bytes++;
    if (c == '\n') lines++;
    if (isspace(c)) in_word = 0;
    else if (!in_word) {
      words++;
      in_word = 1;
    }
  }
  if (ferror(stdin)) return 1;
  printf("lines=%u words=%u bytes=%u\n", lines, words, bytes);
  return 0;
}
