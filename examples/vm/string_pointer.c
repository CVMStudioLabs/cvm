#include <stdio.h>
static const char *message = "prefix:ready";
int main(void) {
  puts(message + 7);
  return 0;
}
