/** @file ESP32-P4 simulator check using logical HAL devices only. */
#include <hal/board.h>
#include <hal/timer.h>
#include <stdio.h>

/** Sample the virtual button after allowing one timer interval for input. */
int main(void) {
  unsigned int start = millis();
  puts(gpio_toggle(CVM_LED_USER) ? "LED on" : "LED off");
  delay_ms(25);
  puts(gpio_get(CVM_BUTTON_USER) ? "pressed" : "released");
  printf("%u\n", millis() - start);
  return 0;
}
