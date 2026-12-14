/* Echo bytes unchanged until EOF, including NUL and 0xff. */
#include <stdio.h>

int main(void) {
  int ch;
  while ((ch = getchar()) != EOF)
    if (putchar(ch) == EOF)
      return 1;
  return 0;
}
