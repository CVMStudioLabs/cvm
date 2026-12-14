#ifndef CVM_HAL_I2C_H
#define CVM_HAL_I2C_H
#include <cvm_devices.h>

static void i2c_write(unsigned int address, unsigned int reg,
                      unsigned int byte) {
  __cvm_native(CVM_I2C_WRITE, address, reg, byte);
}
static unsigned int i2c_read(unsigned int address, unsigned int reg) {
  return __cvm_native(CVM_I2C_READ, address, reg);
}
#endif
