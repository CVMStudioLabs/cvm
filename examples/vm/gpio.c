#include <gpio.h>

int main(void) {
  gpio_set(LED_GREEN);
  if (GPIO_OUTPUT != LED_GREEN)
    return 1;
  GPIO_OUTPUT |= 1;
  gpio_clear(LED_GREEN);
  return GPIO_OUTPUT != 1 || gpio_read() != GPIO_INPUT;
}
