/** @file blink.c
 *  @brief Blink the onboard LED using the board clock.
 */
#include <hal/board.h>
#include <hal/timer.h>
#include <stdio.h>

/** Blink twice. Step through the loop to inspect each transition. */
int main(void) {
  int edge;
  for (edge = 0; edge < 4; ++edge) {
    puts(gpio_toggle(CVM_LED_GREEN) ? "LED on" : "LED off");
    delay_ms(250);
  }
  return 0;
}
