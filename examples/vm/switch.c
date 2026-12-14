#include <stdio.h>

int main(void) {
  int c;
  while ((c = getchar()) != EOF) {
    switch (c) {
    case 'a':
      putchar('X');
      break;
    case 'b':
      continue;
    default:
      putchar(c);
    }
  }
  return 0;
}
