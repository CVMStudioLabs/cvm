#include <fixed.h>
int main(void) {
  fixed_t half = fx_div(fx_from_int(1), fx_from_int(2));
  fixed_t x = fx_add(fx_from_int(3), half);
  if (fx_mul(x, fx_from_int(2)) != fx_from_int(7)) return 1;
  if (fx_sub(x, half) != fx_from_int(3) || fx_mod(-x, 65536) != -half) return 2;
  if (fx_abs(-x) != x || fx_neg(x) != -x) return 3;
  if (fx_mul_q(1, -1, 1) != -1 || fx_div_q(-1, 2, 0) != -1) return 4;
  return fx_status();
}
