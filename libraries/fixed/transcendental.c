/** @file
 * @brief Range-reduced exponentials and logarithms in binary fixed point.
 */
#include "internal.h"

#define ONE29 536870912
#define LN2_26 46516320

/* Return log(magnitude * 2^-bits) with 26 fraction bits. Normalize to
   [1,2) in Q3.29. With z=(m-1)/(m+1), |z| <= 1/3. */
static int logarithm(unsigned magnitude, int bits) {
  int e = 29 - bits, m, z, square, term, sum, i;
  while (magnitude < ONE29) {
    magnitude <<= 1;
    e--;
  }
  while (magnitude >= 2 * ONE29) {
    magnitude >>= 1;
    e++;
  }
  m = magnitude;
  z = fx_div_q(m - ONE29, m + ONE29, 29);
  square = fx_mul_q(z, z, 29);
  term = sum = z;
  for (i = 3; i <= 21; i += 2) {
    term = fx_mul_q(term, square, 29);
    if (!term)
      break;
    sum += (term + i / 2) / i;
  }
  return e * LN2_26 + (sum + 2) / 4;
}

static int log_value(int x, int bits, int decimal) {
  int result;
  if (!fx_check(bits))
    return 0;
  if (x <= 0) {
    fx_fault(FX_DOMAIN);
    return 0;
  }
  result = logarithm(x, bits);
  if (decimal)
    result = fx_mul_q(result, 29145009, 26);
  return fx_rescale(result, 26, bits);
}

fixed_t fx_log_q(fixed_t x, int bits) { return log_value(x, bits, 0); }
fixed_t fx_log10_q(fixed_t x, int bits) { return log_value(x, bits, 1); }

/* Divide by ln(2) to put the series argument within half a binary octave.
   Track the exponent separately until the final rounding. */
static int exponential(FxWide *magnitude, int minus, int bits, int negative) {
  int k, r, sum = ONE29, term = ONE29, i, shift;
  FxWide result;
  if (magnitude->hi || magnitude->lo > 32u * LN2_26)
    return minus ? 0 : fx_finish(0, 1, negative);
  k = (magnitude->lo + LN2_26 / 2) / LN2_26;
  r = ((int)magnitude->lo - k * LN2_26) * 8;
  if (minus) {
    r = -r;
    k = -k;
  }
  for (i = 1; i <= 11; i++) {
    term = fx_mul_q(term, r, 29);
    term = (term + (term < 0 ? -i / 2 : i / 2)) / i;
    if (!term)
      break;
    sum += term;
  }
  shift = k + bits - 29;
  if (shift < -30)
    return 0;
  if (shift > 31)
    return fx_finish(0, 1, negative);
  fx_shift(&result, sum, shift > 0 ? shift : 0);
  if (shift < 0)
    fx_reduce(&result, -shift);
  return fx_finish(result.lo, result.hi, negative);
}

fixed_t fx_exp_q(fixed_t x, int bits) {
  FxWide n;
  if (!fx_check(bits))
    return 0;
  fx_shift(&n, fx_magnitude(x), 26);
  fx_reduce(&n, bits);
  return exponential(&n, x < 0, bits, 0);
}

/* Integral powers need no logarithmic approximation. Preserve the low word
   through overflow so FX_WRAP remains exact for large exponents. */
static int integer_power(unsigned base, unsigned power, int bits, int negative) {
  FxWide product;
  unsigned result = 1u << bits;
  int overflow = 0;
  while (power) {
    if (power & 1) {
      fx_product(&product, result, base);
      if (product.hi)
        overflow = 1;
      result = product.lo;
    }
    power >>= 1;
    if (power) {
      fx_product(&product, base, base);
      if (product.hi)
        overflow = 1;
      base = product.lo;
    }
  }
  return fx_finish(result, overflow, negative);
}

fixed_t fx_pow_q(fixed_t x, fixed_t y, int bits) {
  FxWide n;
  int logarithmic, negative;
  if (!fx_check(bits))
    return 0;
  if (!y)
    return fx_from_int_q(1, bits);
  if (!x)
    return y < 0 ? fx_zero_divisor(1) : 0;
  if (x < 0 && ((unsigned)y & ((1u << bits) - 1))) {
    fx_fault(FX_DOMAIN);
    return 0;
  }
  if ((unsigned)y == (1u << bits) && y > 0)
    return x;
  negative = x < 0 && ((fx_magnitude(y) >> bits) & 1);
  if (y > 0 && !(((unsigned)x | (unsigned)y) & ((1u << bits) - 1)))
    return integer_power(fx_magnitude(x) >> bits, (unsigned)y >> bits, bits,
                         negative);
  logarithmic = logarithm(fx_magnitude(x), bits);
  fx_product(&n, fx_magnitude(logarithmic), fx_magnitude(y));
  fx_reduce(&n, bits);
  return exponential(&n, (logarithmic < 0) != (y < 0), bits, negative);
}
fixed_t fx_exp(fixed_t x) { return fx_exp_q(x, FIXED_FRAC_BITS); }
fixed_t fx_log(fixed_t x) { return fx_log_q(x, FIXED_FRAC_BITS); }
fixed_t fx_log10(fixed_t x) { return fx_log10_q(x, FIXED_FRAC_BITS); }
fixed_t fx_pow(fixed_t x, fixed_t y) { return fx_pow_q(x, y, FIXED_FRAC_BITS); }
