/** @file
 * @brief Range-reduced exponentials and logarithms in binary fixed point.
 */

#define ONE29 536870912
#define LN2_26 46516320

/* Return log(magnitude * 2^-bits) with 26 fraction bits. Normalize to
   [1,2) in Q3.29. With z=(m-1)/(m+1), |z| <= 1/3. */
static FxInt logarithm(FX_CONTEXT FxWord magnitude, FxInt bits) {
  FxInt e = 29 - bits, m, z, square, term, sum, i;
  while (magnitude < ONE29) {
    magnitude <<= 1;
    e--;
  }
  while (magnitude >= 2 * ONE29) {
    magnitude >>= 1;
    e++;
  }
  m = magnitude;
  z = fx_div_q(FX_PASS m - ONE29, m + ONE29, 29);
  square = fx_mul_q(FX_PASS z, z, 29);
  term = sum = z;
  for (i = 3; i <= 21; i += 2) {
    term = fx_mul_q(FX_PASS term, square, 29);
    if (!term)
      break;
    sum += (term + i / 2) / i;
  }
  return e * LN2_26 + (sum + 2) / 4;
}

static FxInt log_value(FX_CONTEXT FxInt x, FxInt bits, FxInt decimal) {
  FxInt result;
  if (!fx_check(FX_PASS bits))
    return 0;
  if (x <= 0) {
    fx_fault(FX_PASS FX_DOMAIN);
    return 0;
  }
  result = logarithm(FX_PASS x, bits);
  if (decimal)
    result = fx_mul_q(FX_PASS result, 29145009, 26);
  return fx_rescale(FX_PASS result, 26, bits);
}

FX_SCOPE fixed_t fx_log_q(FX_CONTEXT fixed_t x, FxInt bits) {
  return log_value(FX_PASS x, bits, 0);
}
FX_SCOPE fixed_t fx_log10_q(FX_CONTEXT fixed_t x, FxInt bits) {
  return log_value(FX_PASS x, bits, 1);
}

/* Divide by ln(2) to put the series argument within half a binary octave.
   Track the exponent separately until the final rounding. */
static FxInt exponential(FX_CONTEXT FxWide *magnitude, FxInt minus, FxInt bits,
                         FxInt negative) {
  FxInt k, r, sum = ONE29, term = ONE29, i, shift;
  FxWide result;
  if (magnitude->hi || magnitude->lo > 32u * LN2_26)
    return minus ? 0 : fx_finish(FX_PASS 0, 1, negative);
  k = (magnitude->lo + LN2_26 / 2) / LN2_26;
  r = ((FxInt)magnitude->lo - k * LN2_26) * 8;
  if (minus) {
    r = -r;
    k = -k;
  }
  for (i = 1; i <= 11; i++) {
    term = fx_mul_q(FX_PASS term, r, 29);
    /* C89 permits either direction for negative signed division. */
    term = term < 0 ? -((-term + i / 2) / i) : (term + i / 2) / i;
    if (!term)
      break;
    sum += term;
  }
  shift = k + bits - 29;
  if (shift < -30)
    return 0;
  if (shift > 31)
    return fx_finish(FX_PASS 0, 1, negative);
  fx_shift(&result, sum, shift > 0 ? shift : 0);
  if (shift < 0)
    fx_reduce(&result, -shift);
  return fx_finish(FX_PASS result.lo, result.hi, negative);
}

FX_SCOPE fixed_t fx_exp_q(FX_CONTEXT fixed_t x, FxInt bits) {
  FxWide n;
  if (!fx_check(FX_PASS bits))
    return 0;
  fx_shift(&n, fx_magnitude(x), 26);
  fx_reduce(&n, bits);
  return exponential(FX_PASS & n, x < 0, bits, 0);
}

/* Integral powers need no logarithmic approximation. Preserve the low word
   through overflow so FX_WRAP remains exact for large exponents. */
static FxInt integer_power(FX_CONTEXT FxWord base, FxWord power, FxInt bits,
                           FxInt negative) {
  FxWide product;
  FxWord result = (FxWord)1 << bits;
  FxInt overflow = 0;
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
  return fx_finish(FX_PASS result, overflow, negative);
}

FX_SCOPE fixed_t fx_pow_q(FX_CONTEXT fixed_t x, fixed_t y, FxInt bits) {
  FxWide n;
  FxInt logarithmic, negative;
  if (!fx_check(FX_PASS bits))
    return 0;
  if (!y)
    return fx_from_int_q(FX_PASS 1, bits);
  if (!x)
    return y < 0 ? fx_zero_divisor(FX_PASS 1) : 0;
  if (x < 0 && ((FxWord)y & (((FxWord)1 << bits) - 1))) {
    fx_fault(FX_PASS FX_DOMAIN);
    return 0;
  }
  if ((FxWord)y == ((FxWord)1 << bits) && y > 0)
    return x;
  negative = x < 0 && ((fx_magnitude(y) >> bits) & 1);
  if (y > 0 && !(((FxWord)x | (FxWord)y) & (((FxWord)1 << bits) - 1)))
    return integer_power(FX_PASS fx_magnitude(x) >> bits, (FxWord)y >> bits,
                         bits, negative);
  logarithmic = logarithm(FX_PASS fx_magnitude(x), bits);
  fx_product(&n, fx_magnitude(logarithmic), fx_magnitude(y));
  fx_reduce(&n, bits);
  return exponential(FX_PASS & n, (logarithmic < 0) != (y < 0), bits, negative);
}
