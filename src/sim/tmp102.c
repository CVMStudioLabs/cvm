#include "tmp102.h"

static void reset(void *ctx) {
  CvmSimTmp102 *sensor = ctx;
  sensor->sixteenths = sensor->initial;
}

static int reading(void *ctx, unsigned index) {
  (void)index;
  return ((CvmSimTmp102 *)ctx)->sixteenths;
}

static int inject(void *ctx, unsigned index, int value) {
  (void)index;
  ((CvmSimTmp102 *)ctx)->sixteenths = value;
  return 0;
}

/* Register 0 is a single big-endian word. Register 1 is configuration,
   so a two-byte read must not use the bus's auto-increment fallback. */
static int high_byte(void *ctx, unsigned char reg, unsigned char *value) {
  if (reg)
    return -1;
  *value = (unsigned char)((unsigned)reading(ctx, 0) >> 4);
  return 0;
}

static unsigned transfer(void *ctx, int sending, Word address, Word reg,
                         unsigned char *data, Word count, Word *done) {
  unsigned sample = (unsigned)reading(ctx, 0);
  (void)address;
  if (sending || reg || count > 2)
    return CVM_I2C_REJECTED;
  data[0] = (unsigned char)(sample >> 4);
  if (count == 2)
    data[1] = (unsigned char)(sample << 4);
  *done = count;
  return CVM_I2C_OK;
}

int cvm_sim_tmp102_attach(CvmSimBus *bus, CvmSimTmp102 *sensor, int initial) {
  static const CvmSimControl input = {"temperature16", "1/16degC", -640, 2000,
                                      0};
  CvmSimOptions *options;
  if (!sensor || initial < input.minimum || initial > input.maximum)
    return -1;
  sensor->device.name = "TMP102";
  sensor->device.context = sensor;
  sensor->device.read = high_byte;
  sensor->device.write = NULL;
  sensor->device.reset = reset;
  if (cvm_sim_attach(bus, 0x48, &sensor->device))
    return -1;
  sensor->initial = sensor->sixteenths = initial;
  options = &bus->options[0x48];
  options->transfer = transfer;
  options->controls = &input;
  options->count = 1;
  options->get = reading;
  options->set = inject;
  return 0;
}
