#include <cvm_devices.h>
int main(void) {
  __cvm_native(CVM_I2C_WRITE, 0x50, 4, __cvm_native(CVM_SPI_TRANSFER, 255));
  return __cvm_native(CVM_I2C_READ, 0x50, 4) != 255;
}
