#include <fixed.h>
#include <limits.h>
int main(void) {
  int q, i;
  char text[45];
  int values[5] = {INT_MIN, -1, 0, 123456789, INT_MAX};
  for (q = 0; q <= 31; q++) {
    for (i = 0; i < 5; i++) {
      if (fx_to_string_q(values[i], text, sizeof text, q, q) < 0) return 1;
      if (fx_from_string_q(text, q) != values[i]) return 2;
    }
  }
  return fx_status();
}
