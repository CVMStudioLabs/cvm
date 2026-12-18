/* Keep each result separate so errors cannot cancel in the accuracy check. */
#include <math.h>
#include "types.h"
#ifdef TRACE
#include "trace.h"
#endif

#ifdef CIRCULAR
#define COUNT 5
#endif
#ifdef GROWTH
#define COUNT 4
#endif
#ifdef VECTOR
#define COUNT 6
#endif

int main(void) {
  unsigned checksum = 0;
  Number values[COUNT];
  int i, j;
  for (i = -64; i < 64; i++) {
    Number x = i * DELTA;
#ifdef CIRCULAR
    values[0] = SINE(x);
    values[1] = COSINE(x);
    values[2] = TANGENT(x);
    values[3] = ATAN(x);
    values[4] = ATAN2(ONE, x);
#endif
#ifdef GROWTH
    Number a = x + FACTOR;
    values[0] = EXP(x);
    values[1] = LOG(a);
    values[2] = LOG10(a);
    values[3] = POWER(a, FACTOR);
#endif
#ifdef VECTOR
    values[0] = ROOT(x + FACTOR);
#ifdef LIBRARY
    values[1] = fx_hypot(x, ONE);
    values[2] = fx_map(x, -ONE, ONE, THREE, -THREE);
    values[3] = fx_min(x, QUARTER);
    values[4] = fx_max(x, -QUARTER);
    values[5] = fx_clamp(x, -QUARTER, QUARTER);
#else
    values[1] = ROOT(x * x + ONE);
    values[2] = THREE + (x + ONE) * (-SIX) / TWO;
    values[3] = x < QUARTER ? x : QUARTER;
    values[4] = x > -QUARTER ? x : -QUARTER;
    values[5] = x < -QUARTER ? -QUARTER : x > QUARTER ? QUARTER : x;
#endif
#endif
    for (j = 0; j < COUNT; j++) {
#ifdef TRACE
      trace(&values[j], sizeof values[j]);
#endif
#ifdef LIBRARY
      checksum = checksum * 33u + values[j];
#else
      checksum = checksum * 33u + (int)(values[j] * SCALE);
#endif
    }
  }
#ifdef LIBRARY
  if (fx_status()) return 1;
#endif
#ifdef TRACE
  return 0;
#else
  return checksum;
#endif
}
