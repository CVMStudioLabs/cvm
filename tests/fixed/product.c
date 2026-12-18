#include "internal.h"
int main(void) {
  FxWide n;
  fx_product(&n, UINT_MAX, UINT_MAX);
  if (n.hi != 0xfffffffeu || n.lo != 1) return 1;
  fx_product(&n, 0x80000000u, 0x80000000u);
  if (n.hi != 0x40000000u || n.lo) return 2;
  fx_product(&n, 65537, 65537);
  return n.hi != 1 || n.lo != 131073;
}
