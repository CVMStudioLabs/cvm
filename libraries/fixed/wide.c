/** @file
 * @brief Unsigned intermediates for fixed-point operations on a 32-bit guest.
 */
#include "internal.h"

/* Each partial product and its two carry terms fit in one unsigned word. */
void fx_product(FxWide *out, unsigned a, unsigned b) {
  unsigned x = a & 65535u, y = b & 65535u;
  unsigned low = x * y;
  unsigned middle = (a >> 16) * y + (low >> 16);
  unsigned carry = middle >> 16;
  middle = (middle & 65535u) + x * (b >> 16);
  out->hi = (a >> 16) * (b >> 16) + carry + (middle >> 16);
  out->lo = (middle << 16) | (low & 65535u);
}

void fx_shift(FxWide *out, unsigned a, int bits) {
  out->hi = bits ? a >> (32 - bits) : 0;
  out->lo = a << bits;
}

/* Replace a two-word dividend with the quotient and return its remainder.
   The caller checks the divisor. Keep the 33rd bit before each trial. */
unsigned fx_quotient(FxWide *value, unsigned divisor) {
  unsigned rem = value->hi % divisor;
  unsigned low = value->lo;
  int i;
  value->hi /= divisor;
  if (!rem) {
    value->lo = low / divisor;
    return low % divisor;
  }
  for (i = 0; i < 32; i++) {
    unsigned carry = rem >> 31;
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

void fx_increment(FxWide *value) {
  value->lo++;
  if (!value->lo)
    value->hi++;
}

/* Scale the magnitude down, rounding half away from zero. */
void fx_reduce(FxWide *value, int bits) {
  unsigned round;
  if (!bits)
    return;
  round = (value->lo >> (bits - 1)) & 1u;
  value->lo = (value->lo >> bits) | (value->hi << (32 - bits));
  value->hi >>= bits;
  if (round)
    fx_increment(value);
}
