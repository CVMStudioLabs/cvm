#include <stdarg.h>

static int sum(int count, ...) {
  va_list args;
  int result = 0;
  va_start(args, count);
  while (count--)
    result += va_arg(args, int);
  va_end(args);
  return result;
}

int main(void) {
  int (*fn)(int, ...) = sum;
  return fn(3, 1, sum(2, 2, 3), -6) || sum(0);
}
