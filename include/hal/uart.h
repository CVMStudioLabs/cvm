#ifndef CVM_HAL_UART_H
#define CVM_HAL_UART_H
#include <cvm_devices.h>

static unsigned int uart_write(unsigned int byte) {
  return __cvm_native(CVM_UART_WRITE, byte);
}
#endif
