#include <hal/timer.h>
#include <stdio.h>

int main(void) {
  unsigned int start = millis();
  delay_ms(250);
  if (millis() - start != 250)
    return 1;
  puts("250 ms elapsed");
  return 0;
}
