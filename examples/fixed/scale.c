#define FIXED_FRAC_BITS 8
#include <fixed.h>
#include <limits.h>
int main(void) {
  fixed_t x = fx_from_int(-3) - 128;
  if (fx_to_int(x) != -3 || fx_round(x) != -1024) return 1;
  if (fx_floor(x) != -1024 || fx_ceil(x) != -768) return 2;
  if (fx_div(256, 512) != 128 || fx_rescale(128, 8, 31) != 1073741824) return 3;
  if (fx_from_int_q(-1, 31) != INT_MIN || fx_to_int_q(INT_MIN, 31) != -1) return 4;
  return fx_status();
}
