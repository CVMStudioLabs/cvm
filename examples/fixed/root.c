#include <fixed.h>
#include <limits.h>
int main(void) {
  if (fx_sqrt(2 * 65536) != 92682 || fx_sqrt(1) != 256) return 1;
  if (fx_sqrt_q(7, 0) != 3 || fx_sqrt_q(6, 0) != 2) return 2;
  if (fx_sqrt_q(INT_MAX, 31) != INT_MAX || fx_status()) return 3;
  return fx_sqrt(-1) || fx_status() != FX_DOMAIN;
}
