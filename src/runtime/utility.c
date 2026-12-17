#include <stdlib.h>
int abs(int n) { return n < 0 ? -n : n; }
long labs(long n) { return n < 0 ? -n : n; }
div_t div(int a, int b) {
  div_t result;
  result.quot = a / b;
  result.rem = a % b;
  return result;
}
ldiv_t ldiv(long a, long b) {
  ldiv_t result;
  result.quot = a / b;
  result.rem = a % b;
  return result;
}

static unsigned state = 1;
void srand(unsigned seed) { state = seed; }
int rand(void) {
  state = 1103515245u * state + 12345u;
  return (state >> 16) & RAND_MAX;
}
