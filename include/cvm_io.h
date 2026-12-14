#ifndef CVM_IO_H
#define CVM_IO_H
#include <cvm_devices.h>

static unsigned int uart_write(unsigned int byte) {
  return __cvm_native(CVM_UART_WRITE, byte);
}
static unsigned int millis(void) { return __cvm_native(CVM_MILLIS); }
static void delay_ms(unsigned int ms) { __cvm_native(CVM_DELAY_MS, ms); }
static unsigned int spi_transfer(unsigned int byte) {
  return __cvm_native(CVM_SPI_TRANSFER, byte);
}
static void i2c_write(unsigned int address, unsigned int reg,
                      unsigned int byte) {
  __cvm_native(CVM_I2C_WRITE, address, reg, byte);
}
static unsigned int i2c_read(unsigned int address, unsigned int reg) {
  return __cvm_native(CVM_I2C_READ, address, reg);
}
#endif
