#include <cvm_io.h>

int main(void) {
  uart_write(spi_transfer('A'));
  uart_write('\n');
  return 0;
}
