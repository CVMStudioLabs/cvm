/* The TMP102 reports signed sixteenths. Convert to Celsius and Fahrenheit. */
#include <fixed.h>
#include <stdio.h>
int main(void) {
  int sample = 380;
  fixed_t celsius = fx_rescale(sample, 4, 16);
  fixed_t fahrenheit = fx_map(celsius, 0, fx_from_int(100),
                              fx_from_int(32), fx_from_int(212));
  if (fx_status()) return 1;
  fx_print(celsius, 2);
  putchar(' ');
  fx_print(fahrenheit, 2);
  putchar('\n');
  return 0;
}
