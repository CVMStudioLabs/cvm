#include <fixed.h>

int main(void) {
  if (sizeof(fixed_t) != 4 || FIXED_FRAC_BITS != 16 || fx_mode() != FX_SATURATE)
    return 1;
  if (!fx_valid_q(0) || !fx_valid_q(31) || fx_valid_q(-1) || fx_valid_q(32))
    return 2;
  if (fx_set_mode(FX_CHECKED) || fx_set_mode(50) != -1 || fx_mode() != FX_CHECKED)
    return 3;
  if (fx_status() != FX_INVALID) return 4;
  fx_clear();
  return fx_status() || fx_set_mode(FX_WRAP);
}
