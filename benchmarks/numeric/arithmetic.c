/* All inputs, products, quotients and running totals are exactly representable.
   The inline path specializes the constant 1.5 to a bounded 3/2 ratio. */
#include "types.h"

int main(void) {
  Number a = THREE, c = SIX, total = 0;
#ifdef LERP
  Number b = QUARTER;
#else
  Number b = FACTOR;
#endif
  int i;
  for (i = 0; i < 4000; i++) {
    Number x = (i & 1) ? a : c;
#ifdef LIBRARY
#ifdef LERP
    total += fx_lerp(x, c, b);
#else
    total += OP(x, b);
#endif
#else
#ifdef LERP
#ifdef INLINE_Q
    total += x + (c - x) / 4;
#else
    total += x + (c - x) * b;
#endif
#endif
#ifdef ADDITION
    total += x + b;
#endif
#ifdef MULTIPLY
#ifdef INLINE_Q
    total += x * 3 / 2;
#else
    total += x * b;
#endif
#endif
#ifdef DIVIDE
#ifdef INLINE_Q
    total += x * 2 / 3;
#else
    total += x / b;
#endif
#endif
#endif
  }
#ifdef LIBRARY
  if (fx_status()) return 1;
#endif
#ifdef SCALE
  return (int)(total * SCALE);
#else
  return total;
#endif
}
