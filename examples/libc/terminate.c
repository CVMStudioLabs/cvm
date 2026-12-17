#include <stdlib.h>
#include <stdio.h>
static void a(void) { putchar('A'); }
static void b(void) { putchar('B'); }
int main(void) {
  if (atexit(a) || atexit(b)) return 1;
  return 0;
}
