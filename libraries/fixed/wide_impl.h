/** @file
 * @brief Unsigned intermediates for fixed-point operations on both guest and
 * native builds.
 */

/* Each partial product and its two carry terms fit in one unsigned word. */
FX_SCOPE void fx_product(FxWide *out, FxWord a, FxWord b) {
  FxWord x = a & 65535u, y = b & 65535u;
  FxWord low = x * y;
  FxWord middle = (a >> 16) * y + (low >> 16);
  FxWord carry = middle >> 16;
  middle = (middle & 65535u) + x * (b >> 16);
  out->hi = (a >> 16) * (b >> 16) + carry + (middle >> 16);
  out->lo = (middle << 16) | (low & 65535u);
}

FX_SCOPE void fx_shift(FxWide *out, FxWord a, int bits) {
  out->hi = bits ? a >> (32 - bits) : 0;
  out->lo = a << bits;
}

/* Replace a two-word dividend with the quotient and return its remainder.
   The caller checks the divisor. Keep the 33rd bit before each trial. */
FX_SCOPE FxWord fx_quotient(FxWide *value, FxWord divisor) {
  FxWord rem = value->hi % divisor;
  FxWord low = value->lo;
  int i;
  value->hi /= divisor;
  if (!rem) {
    value->lo = low / divisor;
    return low % divisor;
  }
  for (i = 0; i < 32; i++) {
    FxWord carry = rem >> 31;
    rem = (rem << 1) | (low >> 31);
    low <<= 1;
    if (carry || rem >= divisor) {
      rem -= divisor;
      low++;
    }
  }
  value->lo = low;
  return rem;
}

FX_SCOPE void fx_increment(FxWide *value) {
  value->lo++;
  if (!value->lo)
    value->hi++;
}

/* Scale the magnitude down, rounding half away from zero. */
FX_SCOPE void fx_reduce(FxWide *value, int bits) {
  FxWord round;
  if (!bits)
    return;
  round = (value->lo >> (bits - 1)) & 1u;
  value->lo = (value->lo >> bits) | (value->hi << (32 - bits));
  value->hi >>= bits;
  if (round)
    fx_increment(value);
}
