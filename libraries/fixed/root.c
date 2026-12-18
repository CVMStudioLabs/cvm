#include "internal.h"

/* Build the integer square root from the most significant bit down.
   The remainder exceeds the rounding midpoint exactly when it exceeds root. */
unsigned fx_root(FxWide *value) {
  unsigned bit, root = 0, remainder;
  FxWide square;
  for (bit = 0x80000000u; bit; bit >>= 1) {
    unsigned trial = root | bit;
    fx_product(&square, trial, trial);
    if (square.hi < value->hi ||
        (square.hi == value->hi && square.lo <= value->lo))
      root = trial;
  }
  fx_product(&square, root, root);
  remainder = value->lo - square.lo;
  if (value->hi - square.hi > (value->lo < square.lo) || remainder > root)
    root++;
  return root;
}

fixed_t fx_sqrt_q(fixed_t x, int bits) {
  FxWide n;
  if (!fx_check(bits))
    return 0;
  if (x < 0) {
    fx_fault(FX_DOMAIN);
    return 0;
  }
  fx_shift(&n, x, bits);
  return fx_finish(fx_root(&n), 0, 0);
}
fixed_t fx_sqrt(fixed_t x) { return fx_sqrt_q(x, FIXED_FRAC_BITS); }
