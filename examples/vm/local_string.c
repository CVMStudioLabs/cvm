#include <stdio.h>
int main(void) {
  char text[] = "cat";
  text[0] = 'b';
  puts(text);
  return 0;
}
