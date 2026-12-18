/* Sweep a radian interval, combining vector length and logarithm. */
#include <fixed.h>
int main(void) {
  unsigned checksum = 0;
  int i;
  for (i = -100; i < 100; i++) {
    fixed_t angle = i * 4096;
    fixed_t x = fx_cos(angle);
    fixed_t y = fx_sin(angle);
    fixed_t radius = fx_hypot(x, y);
    fixed_t z = fx_log(131072 + x);
    checksum = checksum * 33u + fx_mul(radius, z) + y;
  }
  if (fx_status()) return 1;
  return checksum;
}
