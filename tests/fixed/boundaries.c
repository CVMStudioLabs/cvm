#include <fixed.h>
#include <limits.h>

int main(void) {
  int mode;
  for (mode = FX_SATURATE; mode <= FX_WRAP; mode++) {
    fx_clear();
    fx_set_mode(mode);
    if (fx_lerp_q(INT_MIN, INT_MAX, 1, 1) != -1)
      return 1;
    if (fx_lerp_q(INT_MAX, INT_MIN, 1, 1) != -1)
      return 2;
    if (fx_mul_q(-1, 1, 1) != -1 || fx_div_q(-1, 2, 0) != -1)
      return 3;
    if (fx_status())
      return 4;
    if (fx_div_q(INT_MIN, 0, 31) != (mode == FX_SATURATE ? INT_MIN : 0))
      return 5;
    if (fx_div_q(0, 0, 16) || fx_status() != FX_DIVZERO)
      return 6;
    if (fx_mul_q(1, 1, -1) || fx_lerp_q(0, 1, 1, 32))
      return 7;
    if (fx_rescale(1, 32, 0) || fx_status() != (FX_INVALID | FX_DIVZERO))
      return 8;
    fx_neg(INT_MIN);
    if (fx_status() != (FX_OVERFLOW | FX_INVALID | FX_DIVZERO))
      return 9;
  }
  return 0;
}
