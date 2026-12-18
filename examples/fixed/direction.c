#include <fixed.h>
#include <limits.h>
int main(void) {
  if (fx_atan(65536) != 51472 || fx_atan(-65536) != -51472) return 1;
  if (fx_atan2(0, -1) != 205887 || fx_atan2(-1, 0) != -102944) return 2;
  if (fx_atan2(1, -1) != 154416 || fx_atan2(-1, -1) != -154416) return 3;
  if (fx_atan2(INT_MIN, INT_MIN) != -154416 || fx_status()) return 4;
  return fx_atan2(0, 0) || fx_status() != FX_DOMAIN;
}
