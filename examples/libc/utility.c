#include <stdlib.h>
int main(void) {
  div_t d;
  ldiv_t l;
  int a;
  d = div(-10, 3);
  l = ldiv(19, 4);
  if (d.quot != -3 || d.rem != -1 || l.quot != 4 || l.rem != 3) return 1;
  srand(99);
  a = rand();
  srand(99);
  return a != rand() || a > RAND_MAX || abs(-2) != 2 || labs(-3) != 3;
}
