/* Same sweep as benchmarks/fixed_math.c. */
#include <math.h>
#include "types.h"
#ifdef TRACE
#include "trace.h"
#endif

int main(void) {
  unsigned checksum = 0;
  int i;
  for (i = -100; i < 100; i++) {
    Number angle = i * STEP;
    Number x = COSINE(angle);
    Number y = SINE(angle);
    Number radius = ROOT(x * x + y * y);
    Number z = LOG(TWO + x);
    Number value = radius * z + y;
#ifdef TRACE
    trace(&value, sizeof value);
#endif
    checksum = checksum * 33u + (int)(value * SCALE);
  }
#ifdef TRACE
  return 0;
#else
  return checksum;
#endif
}
