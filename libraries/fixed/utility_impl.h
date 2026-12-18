/** @file
 * @brief Sensor range conversion and vector length without early saturation.
 */

FX_SCOPE fixed_t fx_min(fixed_t a, fixed_t b) { return a < b ? a : b; }
FX_SCOPE fixed_t fx_max(fixed_t a, fixed_t b) { return a > b ? a : b; }
FX_SCOPE fixed_t fx_clamp(FX_CONTEXT fixed_t x, fixed_t low, fixed_t high) {
  if (low > high) {
    fx_fault(FX_PASS FX_INVALID);
    return 0;
  }
  return fx_max(low, fx_min(high, x));
}

static FxWord distance(FxInt a, FxInt b) {
  return a >= b ? (FxWord)a - b : (FxWord)b - a;
}

/* Form start + (end - start) * ratio. Add the integer offset before
   rounding so a negative halfway result is rounded away from zero. */
static FxInt interpolate(FX_CONTEXT FxInt start, FxInt end, FxWord num,
                         FxWord den, FxInt minus) {
  FxWide n;
  FxWord r, base = fx_magnitude(start);
  FxInt negative = (end < start) != minus;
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
  return fx_finish(FX_PASS n.lo, n.hi, negative);
}

FX_SCOPE fixed_t fx_map(FX_CONTEXT fixed_t x, fixed_t a, fixed_t b, fixed_t low,
                        fixed_t high) {
  if (a == b)
    return fx_zero_divisor(FX_PASS 0);
  return interpolate(FX_PASS low, high, distance(x, a), distance(b, a),
                     (x < a) != (b < a));
}

FX_SCOPE fixed_t fx_hypot(FX_CONTEXT fixed_t x, fixed_t y) {
  FxWide a, b;
  FxWord u = fx_magnitude(x), v = fx_magnitude(y);
  fx_product(&a, u, u);
  fx_product(&b, v, v);
  a.lo += b.lo;
  a.hi += b.hi + (a.lo < b.lo);
  return fx_finish(FX_PASS fx_root(&a), 0, 0);
}
