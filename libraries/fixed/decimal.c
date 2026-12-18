/** @file
 * @brief Exact binary/decimal conversion without a floating-point intermediary.
 */
#include "internal.h"
#include <stdio.h>

static int space(int c) { return c == ' ' || (c >= 9 && c <= 13); }
static int digit(int c) { return c >= '0' && c <= '9'; }

fixed_t fx_from_string_q(const char *s, int bits) {
  FxWide n;
  unsigned whole = 0, fraction = 0, d;
  int negative, any = 0, overflow = 0, count = 0, i, j, carry;
  unsigned char digits[32];
  if (!fx_check(bits))
    return 0;
  if (!s) {
    fx_fault(FX_INVALID);
    return 0;
  }
  while (space(*s))
    s++;
  negative = *s == '-';
  if (negative || *s == '+')
    s++;
  while (digit(*s)) {
    any = 1;
    d = *s++ - '0';
    if (whole > (UINT_MAX - d) / 10u)
      overflow = 1;
    whole = whole * 10u + d;
  }
  if (*s == '.') {
    s++;
    /* All halfway thresholds terminate within bits + 1 decimal places. */
    while (digit(*s)) {
      any = 1;
      if (count <= bits)
        digits[count++] = *s - '0';
      s++;
    }
  }
  while (space(*s))
    s++;
  if (!any || *s) {
    fx_fault(FX_INVALID);
    return 0;
  }
  fx_shift(&n, whole, bits);
  if (count) {
    for (i = 0; i <= bits; i++) {
      carry = 0;
      for (j = count - 1; j >= 0; j--) {
        int v = digits[j] * 2 + carry;
        digits[j] = v % 10;
        carry = v / 10;
      }
      if (i < bits)
        fraction = (fraction << 1) | carry;
      else
        fraction += carry;
    }
    n.lo += fraction;
    if (n.lo < fraction)
      overflow = 1;
  }
  return fx_finish(n.lo, n.hi || overflow, negative);
}

/* Return the required character count, excluding the terminator. */
int fx_to_string_q(fixed_t x, char *s, size_t size, int places, int bits) {
  char text[45], reverse[10];
  int n = 0, i, k = 0, negative = x < 0;
  unsigned whole, rem, mask;
  FxWide part;
  if (size && s)
    *s = 0;
  if (!fx_check(bits) || places < 0 || places > 31 || (!s && size)) {
    fx_fault(FX_INVALID);
    return -1;
  }
  mask = (1u << bits) - 1;
  whole = fx_magnitude(x) >> bits;
  rem = fx_magnitude(x) & mask;
  if (negative)
    text[n++] = '-';
  do {
    reverse[k++] = '0' + whole % 10;
    whole /= 10;
  } while (whole);
  while (k)
    text[n++] = reverse[--k];
  if (places)
    text[n++] = '.';
  for (i = 0; i < places; i++) {
    fx_product(&part, rem, 10);
    rem = part.lo & mask;
    part.lo -= rem;
    fx_reduce(&part, bits);
    text[n++] = '0' + part.lo;
  }
  if (bits && rem >= (1u << (bits - 1))) {
    for (i = n - 1; i >= negative; i--) {
      if (text[i] == '.')
        continue;
      if (text[i] != '9') {
        text[i]++;
        break;
      }
      text[i] = '0';
    }
    if (i < negative) {
      for (i = n; i > negative; i--)
        text[i] = text[i - 1];
      text[negative] = '1';
      n++;
    }
  }
  if (size) {
    if (size <= (unsigned)n)
      fx_fault(FX_BUFFER);
    for (i = 0; i < n && (unsigned)i + 1 < size; i++)
      s[i] = text[i];
    s[i] = 0;
  }
  return n;
}

int fx_print_q(fixed_t x, int places, int bits) {
  char text[45];
  int i, n = fx_to_string_q(x, text, sizeof text, places, bits);
  for (i = 0; i < n; i++)
    if (putchar(text[i]) == EOF)
      return -1;
  return n;
}
fixed_t fx_from_string(const char *s) {
  return fx_from_string_q(s, FIXED_FRAC_BITS);
}
int fx_to_string(fixed_t x, char *s, size_t size, int places) {
  return fx_to_string_q(x, s, size, places, FIXED_FRAC_BITS);
}
int fx_print(fixed_t x, int places) {
  return fx_print_q(x, places, FIXED_FRAC_BITS);
}
