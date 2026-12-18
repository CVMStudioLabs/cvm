#include <fixed.h>
#include <limits.h>
int main(void) {
  if (fx_clamp(-20, 0, 10) || fx_clamp(32, 0, 10) != 10) return 1;
  if (fx_map(0, INT_MIN, INT_MAX, INT_MIN, INT_MAX)) return 2;
  if (fx_map(3, 4, 0, 10, 30) != 15) return 3;
  if (fx_lerp(INT_MIN, INT_MAX, 32768) != -1 || fx_lerp(10, -1, 32768) != 5) return 4;
  if (fx_hypot(-300000, 400000) != 500000 || fx_status()) return 5;
  fx_hypot(INT_MIN, INT_MIN);
  return fx_status() != FX_OVERFLOW;
}
