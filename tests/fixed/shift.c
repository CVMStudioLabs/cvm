#include "internal.h"
int main(void) {
  FxWide n;
  int q;
  for (q = 0; q <= 31; q++) {
    fx_shift(&n, UINT_MAX, q);
    fx_reduce(&n, q);
    if (n.hi || n.lo != UINT_MAX) return 1;
  }
  n.hi = 1;
  n.lo = UINT_MAX;
  fx_reduce(&n, 1);
  return n.hi != 1 || n.lo;
}
