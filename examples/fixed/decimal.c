#include <fixed.h>
int main(void) {
  fixed_t t = fx_add(fx_from_string("23.75"), fx_from_string("1.25"));
  if (fx_print(t, 2) != 5) return 1;
  if (fx_from_string("  -.5  ") != -32768) return 2;
  if (fx_from_string_q("0.00000000023283064365386962890625", 31) != 1) return 3;
  if (fx_from_string_q("-0.00000000023283064365386962890624", 31)) return 4;
  return fx_status();
}
