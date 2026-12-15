#include "hal.h"
#include <string.h>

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

/* Stage bytes so a driver never receives a guest pointer. Check the full
   range before bus activity. A partial read updates only its valid prefix. */
static int transaction(CvmHal *hal, int sending, const Word *args,
                       Word *result) {
  const Cvm *vm = hal->transfer_vm;
  Word addr = args[0], reg = args[1], offset = args[2], n = args[3], done = 0;
  unsigned char data[CVM_I2C_MAX] = {0};
  unsigned status;
  if (!hal->i2c || !hal->transfer) {
    *result = CVM_I2C_UNAVAILABLE;
    return 0;
  }
  if (addr < 8 || addr > 0x77 || reg > 255 || !offset || !n ||
      n > CVM_I2C_MAX || !vm->memory || offset >= vm->memory_size ||
      n > vm->memory_size - offset) {
    *result = CVM_I2C_RANGE;
    return 0;
  }
  if (sending)
    memcpy(data, vm->memory + offset, n);
  status = hal->transfer(hal->i2c->context, sending, addr, reg, data, n, &done);
  if (done > n || status > CVM_I2C_RANGE || (!status && done != n))
    return -1;
  if (!sending && done)
    memcpy(vm->memory + offset, data, done);
  *result = (done << 8) | status;
  return 0;
}
static int receive_bytes(void *ctx, const Word *args, Word *result) {
  return transaction(ctx, 0, args, result);
}
static int send_bytes(void *ctx, const Word *args, Word *result) {
  return transaction(ctx, 1, args, result);
}
void cvm_hal_transfers(CvmHal *hal, const Cvm *vm, CvmI2cTransfer transfer) {
  hal->transfer_vm = vm;
  hal->transfer = transfer;
  hal->services[CVM_I2C_RECEIVE].arity = 4;
  hal->services[CVM_I2C_RECEIVE].call = vm ? receive_bytes : NULL;
  hal->services[CVM_I2C_SEND].arity = 4;
  hal->services[CVM_I2C_SEND].call = vm ? send_bytes : NULL;
}
