/* Fractional sensor units, calibration by a ratio, then low-pass filtering. */
#include <fixed.h>
#ifdef TRACE
#include "numeric/trace.h"
#endif
int main(void) {
  fixed_t filtered = 0;
  unsigned checksum = 0;
  int i;
  for (i = 0; i < 2000; i++) {
    fixed_t c = fx_rescale((i * 17 % 1800) - 640, 4, 16);
    fixed_t f = fx_add(fx_div(fx_mul(c, 9 * 65536), 5 * 65536), 32 * 65536);
    filtered = fx_lerp(filtered, f, 16384);
#ifdef TRACE
    trace(&filtered, sizeof filtered);
#endif
    checksum = checksum * 33u + filtered;
  }
  if (fx_status()) return 1;
#ifdef TRACE
  return 0;
#else
  return checksum;
#endif
}
