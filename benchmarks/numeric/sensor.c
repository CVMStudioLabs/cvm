/* Same conversion and quarter-step filter as benchmarks/fixed.c.
   The integer shortcut truncates and assumes bounded input. */
#include "types.h"
#ifdef TRACE
#include "trace.h"
#endif

int main(void) {
  Number filtered = 0;
  unsigned checksum = 0;
  int i;
  for (i = 0; i < 2000; i++) {
#ifdef INLINE_Q
    Number c = ((i * 17 % 1800) - 640) * 4096;
    Number f = c * 9 / 5 + 32 * ONE;
    filtered += (f - filtered) / 4;
    checksum = checksum * 33u + filtered;
#else
    Number c = ((i * 17 % 1800) - 640) * STEP;
    Number f = c * NINE / FIVE + OFFSET;
    filtered += (f - filtered) / FOUR;
    checksum = checksum * 33u + (int)(filtered * SCALE);
#endif
#ifdef TRACE
    trace(&filtered, sizeof filtered);
#endif
  }
#ifdef TRACE
  return 0;
#else
  return checksum;
#endif
}
