#define FIXED_FRAC_BITS 8
#include <fixed.h>

int main(void) {
  if (fx_sin(0) || fx_cos(0) != 256 || fx_tan(0))
    return 1;
  if (fx_atan(256) != 201 || fx_atan2(256, -256) != 603)
    return 2;
  if (fx_log(256) || fx_log10(2560) != 256)
    return 3;
  if (fx_exp(0) != 256 || fx_pow(512, -256) != 128)
    return 4;
  if (fx_sqrt(1024) != 512 || fx_hypot(768, 1024) != 1280)
    return 5;
  return fx_status();
}
