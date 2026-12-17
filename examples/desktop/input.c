#include <stdio.h>
int main(void) {
  int value = getchar();
  if (value != EOF)
    putchar(value);
  return 0;
}
