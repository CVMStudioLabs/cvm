#include "hal.h"

static int set_bits(void *ctx, const Word *args, Word *result) {
  const CvmGpio *gpio = ((CvmHal *)ctx)->gpio;
  return gpio->set(gpio->context, args[0], result);
}

static int clear_bits(void *ctx, const Word *args, Word *result) {
  const CvmGpio *gpio = ((CvmHal *)ctx)->gpio;
  return gpio->clear(gpio->context, args[0], result);
}

static int read_bits(void *ctx, const Word *args, Word *result) {
  const CvmGpio *gpio = ((CvmHal *)ctx)->gpio;
  (void)args;
  return gpio->read(gpio->context, result);
}

void cvm_hal_gpio(CvmHal *hal, const CvmGpio *gpio) {
  hal->gpio = gpio;
  hal->services[CVM_GPIO_SET].arity = 1;
  hal->services[CVM_GPIO_SET].call = gpio && gpio->set ? set_bits : NULL;
  hal->services[CVM_GPIO_CLEAR].arity = 1;
  hal->services[CVM_GPIO_CLEAR].call = gpio && gpio->clear ? clear_bits : NULL;
  hal->services[CVM_GPIO_READ].call = gpio && gpio->read ? read_bits : NULL;
}
