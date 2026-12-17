#include <stdio.h>
#include <limits.h>
#include <string.h>
int main(void) {
  char text[80];
  int count = -1;
  sprintf(text, "%d %lu %#x %#o %c%% input%n", INT_MIN, UINT_MAX, 42, 8, 'A', &count);
  if (strcmp(text, "-2147483648 4294967295 0x2a 010 A% input") || count != strlen(text))
    return 1;
  return printf("%s\n", text) != count + 1;
}
