#include <sensors/emc2101.h>
#include <stdio.h>

int main(void) {
  int degrees;
  if (!emc2101_identify()) {
    puts("Unexpected device");
    return 1;
  }
  degrees = emc2101_temperature();
  if (degrees < 0) {
    putchar('-');
    degrees = -degrees;
  }
  if (degrees >= 100)
    putchar('1');
  if (degrees >= 10)
    putchar('0' + degrees / 10 % 10);
  putchar('0' + degrees % 10);
  puts(" C");
  return 0;
}
