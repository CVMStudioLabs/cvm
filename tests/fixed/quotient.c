#include "internal.h"
int main(void) {
  FxWide n;
  unsigned r;
  n.hi = 0xfffffffeu;
  n.lo = 0xffffffffu;
  r = fx_quotient(&n, UINT_MAX);
  if (r != 0xfffffffeu || n.hi || n.lo != UINT_MAX) return 1;
  n.hi = n.lo = UINT_MAX;
  r = fx_quotient(&n, 3);
  if (r || n.hi != 0x55555555u || n.lo != n.hi) return 2;
  return fx_quotient(&n, 1) || n.lo != 0x55555555u;
}
