/** @file
 * @brief Sensor range conversion and vector length without early saturation.
 */
#include "internal.h"

fixed_t fx_min(fixed_t a, fixed_t b) { return a < b ? a : b; }
fixed_t fx_max(fixed_t a, fixed_t b) { return a > b ? a : b; }
fixed_t fx_clamp(fixed_t x, fixed_t low, fixed_t high) {
  if (low > high) {
    fx_fault(FX_INVALID);
    return 0;
  }
  return fx_max(low, fx_min(high, x));
}

static unsigned distance(int a, int b) {
  return a >= b ? (unsigned)a - b : (unsigned)b - a;
}

/* Form start + (end - start) * ratio. Add the integer offset before
   rounding so a negative halfway result is rounded away from zero. */
static int interpolate(int start, int end, unsigned num, unsigned den,
                       int minus) {
  FxWide n;
  unsigned r, base = fx_magnitude(start);
  int negative = (end < start) != minus;
  fx_product(&n, distance(end, start), num);
  r = fx_quotient(&n, den);
  if (negative == (start < 0)) {
    n.lo += base;
    if (n.lo < base)
      n.hi++;
  } else if (n.hi || n.lo >= base) {
    if (n.lo < base)
      n.hi--;
    n.lo -= base;
  } else {
    n.lo = base - n.lo;
    negative = !negative;
    if (r) {
      n.lo--;
      r = den - r;
    }
  }
  if (r >= den - r)
    fx_increment(&n);
  return fx_finish(n.lo, n.hi, negative);
}

fixed_t fx_map(fixed_t x, fixed_t a, fixed_t b, fixed_t low, fixed_t high) {
  if (a == b)
    return fx_zero_divisor(0);
  return interpolate(low, high, distance(x, a), distance(b, a),
                     (x < a) != (b < a));
}

#ifndef CVM_FIXED_HAL
fixed_t fx_lerp_q(fixed_t a, fixed_t b, fixed_t t, int bits) {
  if (!fx_check(bits))
    return 0;
  return interpolate(a, b, fx_magnitude(t), 1u << bits, t < 0);
}
#endif

fixed_t fx_hypot(fixed_t x, fixed_t y) {
  FxWide a, b;
  unsigned u = fx_magnitude(x), v = fx_magnitude(y);
  fx_product(&a, u, u);
  fx_product(&b, v, v);
  a.lo += b.lo;
  a.hi += b.hi + (a.lo < b.lo);
  return fx_finish(fx_root(&a), 0, 0);
}
#ifndef CVM_FIXED_HAL
fixed_t fx_lerp(fixed_t a, fixed_t b, fixed_t t) {
  return fx_lerp_q(a, b, t, FIXED_FRAC_BITS);
}
#endif
