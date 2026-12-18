#include <fixed.h>
int main(void) {
  fixed_t half_pi = 102944;
  if (fx_sin(0) || fx_cos(0) != 65536 || fx_tan(0)) return 1;
  if (fx_sin(half_pi) != 65536 || fx_cos(half_pi)) return 2;
  if (fx_sin(-half_pi) != -65536 || fx_cos(205887) != -65536) return 3;
  if (fx_sin(65536) != 55147 || fx_cos(65536) != 35409) return 4;
  if (fx_abs(fx_tan(51472) - 65536) > 1) return 5;
  return fx_status();
}
