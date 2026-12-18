/* Sweep a radian interval, combining vector length and logarithm. */
#include <fixed.h>
#ifdef TRACE
#include "numeric/trace.h"
#endif
int main(void) {
  unsigned checksum = 0;
  int i;
  for (i = -100; i < 100; i++) {
    fixed_t angle = i * 4096;
    fixed_t x = fx_cos(angle);
    fixed_t y = fx_sin(angle);
    fixed_t radius = fx_hypot(x, y);
    fixed_t z = fx_log(131072 + x);
#ifdef TRACE
    fixed_t value = fx_mul(radius, z) + y;
    trace(&value, sizeof value);
#endif
    checksum = checksum * 33u + fx_mul(radius, z) + y;
  }
  if (fx_status()) return 1;
#ifdef TRACE
  return 0;
#else
  return checksum;
#endif
}
