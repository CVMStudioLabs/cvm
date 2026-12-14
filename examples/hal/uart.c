/* The host chooses whether the console and raw UART share a driver. */
#include <hal/uart.h>
#include <stdio.h>

int main(void) {
  puts("console");
  uart_write('U');
  uart_write('\n');
  return 0;
}
