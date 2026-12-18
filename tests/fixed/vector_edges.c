#include <fixed.h>
#include <limits.h>

int main(void) {
  if (fx_hypot(-3, -4) != 5 || fx_hypot(0, 0))
    return 1;
  if (fx_map(0, INT_MAX, INT_MIN, INT_MIN, INT_MAX) != -1)
    return 2;
  if (fx_map(1, 0, 2, -1, 0) != -1)
    return 3;
  if (fx_min(INT_MIN, INT_MAX) != INT_MIN || fx_max(-1, 0))
    return 4;
  if (fx_clamp(-17, -10, -5) != -10 || fx_status())
    return 5;
  if (fx_clamp(0, 2, -2) || fx_status() != FX_INVALID)
    return 6;
  if (fx_map(10, 5, 5, 1, 2) || fx_status() != (FX_INVALID | FX_DIVZERO))
    return 7;
  if (fx_hypot(INT_MIN, INT_MIN) != INT_MAX)
    return 8;
  return fx_status() != (FX_INVALID | FX_DIVZERO | FX_OVERFLOW);
}
