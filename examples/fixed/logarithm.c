#include <fixed.h>
int main(void) {
  if (fx_log(65536) || fx_log(131072) != 45426) return 1;
  if (fx_log10(6553600) != 131072 || fx_exp(65536) != 178145) return 2;
  if (fx_exp(-65536) != 24109 || fx_log(32768) != -45426) return 3;
  if (fx_status() || fx_exp_q(-100, 0)) return 4;
  return fx_log(0) || fx_status() != FX_DOMAIN;
}
