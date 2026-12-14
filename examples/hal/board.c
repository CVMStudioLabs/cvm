/* Compile once. The board selects the LED line and optional button. */
#include <hal/board.h>
#include <stdio.h>

int main(void) {
  if ((hal_version() >> 16) != 1 ||
      !hal_available(CVM_GPIO_TOGGLE, CVM_LED_GREEN))
    return 1;
  puts(gpio_toggle(CVM_LED_GREEN) ? "LED on" : "LED off");
  if (hal_available(CVM_GPIO_GET, CVM_BUTTON_USER))
    puts(gpio_get(CVM_BUTTON_USER) ? "button pressed" : "button released");
  else
    puts("no button");
  return 0;
}
