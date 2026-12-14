#include "hal.h"

static int write_register(void *ctx, const Word *args, Word *result) {
  const CvmI2c *bus = ((CvmHal *)ctx)->i2c;
  *result = (unsigned char)args[2];
  return bus->write(bus->context, args[0], args[1], (unsigned char)*result);
}

static int read_register(void *ctx, const Word *args, Word *result) {
  const CvmI2c *bus = ((CvmHal *)ctx)->i2c;
  unsigned char byte;
  if (bus->read(bus->context, args[0], args[1], &byte))
    return -1;
  *result = byte;
  return 0;
}

void cvm_hal_i2c(CvmHal *hal, const CvmI2c *bus) {
  hal->i2c = bus;
  hal->services[CVM_I2C_WRITE].arity = 3;
  hal->services[CVM_I2C_WRITE].call = bus && bus->write ? write_register : NULL;
  hal->services[CVM_I2C_READ].arity = 2;
  hal->services[CVM_I2C_READ].call = bus && bus->read ? read_register : NULL;
}
