/* Only the untimed validation image emits the exact guest representation. */
#include <stdio.h>
static void trace(const void *value, int size) {
  const unsigned char *p = value;
  while (size--) putchar(*p++);
}
