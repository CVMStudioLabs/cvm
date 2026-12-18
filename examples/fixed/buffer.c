#include <fixed.h>
#include <limits.h>
int main(void) {
  char s[8];
  if (fx_to_string(fx_from_string("-9.999"), s, sizeof s, 2) != 6) return 1;
  if (s[0] != '-' || s[1] != '1' || s[2] != '0' || s[3] != '.' || s[5] != '0' || s[6]) return 2;
  if (fx_to_string_q(INT_MIN, NULL, 0, 0, 0) != 11 || fx_status()) return 3;
  if (fx_to_string(65536, s, 3, 3) != 5 || s[2] || fx_status() != FX_BUFFER) return 4;
  fx_clear();
  if (fx_from_string("1.2.3") || fx_from_string(".") || fx_from_string(NULL)) return 5;
  return fx_status() != FX_INVALID;
}
