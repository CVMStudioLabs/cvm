#include <hal/board.h>
#include <stdio.h>

int main(void) {
  puts(gpio_toggle(CVM_LED_GREEN) ? "LED on" : "LED off");
  return 0;
}
