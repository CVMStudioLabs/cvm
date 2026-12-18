#include <stdarg.h>
static double sum(int count, ...) {
  va_list args;
  double value = 0;
  va_start(args, count);
  while (count--)
    value += va_arg(args, double);
  va_end(args);
  return value;
}
int main(void) { return sum(3, .5f, 1.25, -1.0L) != .75; }
