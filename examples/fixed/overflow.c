#include <fixed.h>
#include <limits.h>
int main(void) {
  if (fx_add(INT_MAX, 1) != INT_MAX || fx_neg(INT_MIN) != INT_MAX) return 1;
  if (fx_sub(INT_MIN, 1) != INT_MIN || fx_status() != FX_OVERFLOW) return 2;
  fx_clear();
  fx_set_mode(FX_CHECKED);
  if (fx_mul(INT_MAX, INT_MAX) || fx_div(1, 0) || fx_rescale(1, 0, 32)) return 3;
  if (fx_status() != (FX_DIVZERO | FX_OVERFLOW | FX_INVALID)) return 4;
  fx_set_mode(FX_WRAP);
  if (fx_add(INT_MAX, 1) != INT_MIN || fx_add(INT_MIN, INT_MIN)) return 5;
  return fx_div_q(INT_MIN, -1, 0) != INT_MIN;
}
