#include <fixed.h>
#include <limits.h>

int main(void) {
  int mode;
  for (mode = FX_SATURATE; mode <= FX_WRAP; mode++) {
    fx_clear();
    fx_set_mode(mode);
    if (fx_atan2(0, 0) || fx_log(0) || fx_log10(-1) || fx_sqrt(-1))
      return 1;
    if (fx_pow(-65536, 32768) || fx_status() != FX_DOMAIN)
      return 2;
    if (fx_pow(0, -65536) != (mode == FX_SATURATE ? INT_MAX : 0))
      return 3;
    if (fx_sin_q(0, -1) || fx_cos_q(0, 32) || fx_exp_q(1, INT_MAX))
      return 4;
    if (fx_status() != (FX_DOMAIN | FX_DIVZERO | FX_INVALID))
      return 5;
    if (fx_cos_q(0, 31) != (mode == FX_SATURATE  ? INT_MAX
                            : mode == FX_CHECKED ? 0
                                                 : INT_MIN))
      return 6;
    if (fx_status() != (FX_DOMAIN | FX_DIVZERO | FX_INVALID | FX_OVERFLOW))
      return 7;
    fx_clear();
    if (fx_pow_q(0, 0, 0) != 1 || fx_exp_q(INT_MIN, 0) || fx_status())
      return 8;
  }
  return 0;
}
