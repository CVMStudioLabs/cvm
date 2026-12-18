/** @file
 * @brief Scale and sign handling. All intermediate magnitudes are unsigned.
 */
#include "internal.h"

unsigned fx_magnitude(int x) { return x < 0 ? 0u - (unsigned)x : (unsigned)x; }

int fx_check(int bits) {
  if (fx_valid_q(bits))
    return 1;
  fx_fault(FX_INVALID);
  return 0;
}

int fx_finish(unsigned low, unsigned high, int negative) {
  unsigned limit = negative ? 0x80000000u : 0x7fffffffu;
  if (high || low > limit) {
    fx_fault(FX_OVERFLOW);
    if (fx_mode() == FX_CHECKED)
      return 0;
    if (fx_mode() == FX_SATURATE)
      return negative ? INT_MIN : INT_MAX;
  }
  return negative ? (int)(0u - low) : (int)low;
}

int fx_zero_divisor(int sign) {
  fx_fault(FX_DIVZERO);
  if (!sign || fx_mode() != FX_SATURATE)
    return 0;
  return sign < 0 ? INT_MIN : INT_MAX;
}

fixed_t fx_neg(fixed_t x) { return fx_finish(fx_magnitude(x), 0, x > 0); }
fixed_t fx_abs(fixed_t x) { return fx_finish(fx_magnitude(x), 0, 0); }

#ifndef CVM_FIXED_HAL
static int combine(int a, int b, int subtract) {
  unsigned x = fx_magnitude(a), y = fx_magnitude(b);
  int neg = a < 0;
  if (neg == ((b < 0) != subtract))
    return fx_finish(x + y, x + y < x, neg);
  if (x >= y)
    return fx_finish(x - y, 0, neg);
  return fx_finish(y - x, 0, !neg);
}

fixed_t fx_add(fixed_t a, fixed_t b) { return combine(a, b, 0); }
fixed_t fx_sub(fixed_t a, fixed_t b) { return combine(a, b, 1); }
#endif

fixed_t fx_mod(fixed_t a, fixed_t b) {
  if (!b)
    return fx_zero_divisor(0);
  return fx_finish(fx_magnitude(a) % fx_magnitude(b), 0, a < 0);
}

#ifndef CVM_FIXED_HAL
fixed_t fx_mul_q(fixed_t a, fixed_t b, int bits) {
  FxWide n;
  if (!fx_check(bits))
    return 0;
  fx_product(&n, fx_magnitude(a), fx_magnitude(b));
  fx_reduce(&n, bits);
  return fx_finish(n.lo, n.hi, (a < 0) != (b < 0));
}

fixed_t fx_div_q(fixed_t a, fixed_t b, int bits) {
  FxWide n;
  unsigned divisor = fx_magnitude(b), remainder;
  if (!fx_check(bits))
    return 0;
  if (!divisor)
    return fx_zero_divisor(a);
  fx_shift(&n, fx_magnitude(a), bits);
  remainder = fx_quotient(&n, divisor);
  if (remainder >= divisor - remainder)
    fx_increment(&n);
  return fx_finish(n.lo, n.hi, (a < 0) != (b < 0));
}

fixed_t fx_rescale(fixed_t x, int from, int to) {
  FxWide n;
  if (!fx_check(from) || !fx_check(to))
    return 0;
  if (from == to)
    return x;
  fx_shift(&n, fx_magnitude(x), to > from ? to - from : 0);
  if (to < from)
    fx_reduce(&n, from - to);
  return fx_finish(n.lo, n.hi, x < 0);
}
#endif

fixed_t fx_from_int_q(int x, int bits) { return fx_rescale(x, 0, bits); }

int fx_to_int_q(fixed_t x, int bits) {
  if (!fx_check(bits))
    return 0;
  return fx_finish(fx_magnitude(x) >> bits, 0, x < 0);
}

fixed_t fx_round_q(fixed_t x, int bits) {
  return fx_from_int_q(fx_rescale(x, bits, 0), bits);
}

static int directed(int x, int bits, int up) {
  unsigned step, fraction, mag = fx_magnitude(x);
  if (!fx_check(bits))
    return 0;
  step = 1u << bits;
  fraction = mag & (step - 1);
  mag -= fraction;
  if (fraction && ((x > 0) == up))
    mag += step;
  return fx_finish(mag, 0, x < 0);
}

fixed_t fx_floor_q(fixed_t x, int bits) { return directed(x, bits, 0); }
fixed_t fx_ceil_q(fixed_t x, int bits) { return directed(x, bits, 1); }
#ifndef CVM_FIXED_HAL
fixed_t fx_mul(fixed_t a, fixed_t b) { return fx_mul_q(a, b, FIXED_FRAC_BITS); }
fixed_t fx_div(fixed_t a, fixed_t b) { return fx_div_q(a, b, FIXED_FRAC_BITS); }
#endif

fixed_t fx_from_int(int x) { return fx_from_int_q(x, FIXED_FRAC_BITS); }
int fx_to_int(fixed_t x) { return fx_to_int_q(x, FIXED_FRAC_BITS); }
fixed_t fx_round(fixed_t x) { return fx_round_q(x, FIXED_FRAC_BITS); }
fixed_t fx_floor(fixed_t x) { return fx_floor_q(x, FIXED_FRAC_BITS); }
fixed_t fx_ceil(fixed_t x) { return fx_ceil_q(x, FIXED_FRAC_BITS); }
