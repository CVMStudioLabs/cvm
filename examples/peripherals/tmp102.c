#include <sensors/tmp102.h>
#include <stdio.h>

int main(void) {
  int sample, degrees, fraction, divisor;
  if (tmp102_sample(&sample)) {
    puts("sensor unavailable");
    return 1;
  }
  if (sample < 0) {
    putchar('-');
    sample = -sample;
  }
  degrees = sample / 16;
  if (degrees >= 100)
    putchar('1');
  if (degrees >= 10)
    putchar('0' + degrees / 10 % 10);
  putchar('0' + degrees % 10);
  putchar('.');
  fraction = sample % 16 * 625;
  for (divisor = 1000; divisor; divisor /= 10)
    putchar('0' + fraction / divisor % 10);
  puts(" C");
  return 0;
}
