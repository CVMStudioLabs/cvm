#include <hal/board.h>
int main(void) {
  if (hal_available(CVM_GPIO_GET, CVM_BUTTON_USER))
    return 1;
  if (!gpio_toggle(CVM_LED_USER))
    return 2;
  return gpio_toggle(CVM_LED_GREEN);
}
