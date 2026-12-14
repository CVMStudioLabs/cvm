#ifndef CVM_HAL_SPI_H
#define CVM_HAL_SPI_H
#include <cvm_devices.h>

static unsigned int spi_transfer(unsigned int byte) {
  return __cvm_native(CVM_SPI_TRANSFER, byte);
}
#endif
