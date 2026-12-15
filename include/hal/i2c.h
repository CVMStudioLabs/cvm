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

/** The low byte carries status. Higher bits count completed bytes. */
static unsigned int i2c_receive(unsigned int address, unsigned int reg,
                                unsigned char *data, unsigned int count) {
  return __cvm_native(CVM_I2C_RECEIVE, address, reg, data, count);
}
static unsigned int i2c_send(unsigned int address, unsigned int reg,
                             const unsigned char *data, unsigned int count) {
  return __cvm_native(CVM_I2C_SEND, address, reg, data, count);
}
static unsigned int i2c_status(unsigned int result) { return result & 255; }
static unsigned int i2c_count(unsigned int result) { return result >> 8; }
#endif
