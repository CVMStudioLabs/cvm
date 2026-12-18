#include <fixed.h>
int main(void) {
  if (fx_pow(-131072, 196608) != -524288) return 1;
  if (fx_pow(262144, -32768) != 32768 || fx_pow(0, 0) != 65536) return 2;
  if (fx_status() || fx_pow(-1, 32768) || fx_status() != FX_DOMAIN) return 3;
  fx_clear();
  fx_set_mode(FX_CHECKED);
  if (fx_exp(20 * 65536) || fx_status() != FX_OVERFLOW) return 4;
  return 0;
}
