#include "emc2101.h"

static int sample(void *ctx, unsigned char reg, unsigned char *value) {
  CvmSimEmc2101 *sensor = ctx;
  switch (reg) {
  case 0xfd:
    *value = 0x16;
    return 0;
  case 0:
    *value = (unsigned char)sensor->celsius;
    return 0;
  default:
    return -1;
  }
}

static void reset(void *ctx) {
  CvmSimEmc2101 *sensor = ctx;
  sensor->celsius = sensor->initial;
}

int cvm_sim_emc2101_set(CvmSimEmc2101 *sensor, int celsius) {
  if (!sensor || celsius < -64 || celsius > 127)
    return -1;
  sensor->celsius = celsius;
  return 0;
}

int cvm_sim_emc2101_init(CvmSimEmc2101 *sensor, int celsius) {
  if (cvm_sim_emc2101_set(sensor, celsius))
    return -1;
  sensor->initial = celsius;
  sensor->device.name = "EMC2101";
  sensor->device.context = sensor;
  sensor->device.read = sample;
  sensor->device.write = NULL;
  sensor->device.reset = reset;
  return 0;
}

static int temperature(void *ctx, unsigned index) {
  (void)index;
  return ((CvmSimEmc2101 *)ctx)->celsius;
}
static int inject(void *ctx, unsigned index, int value) {
  (void)index;
  return cvm_sim_emc2101_set(ctx, value);
}
int cvm_sim_emc2101_attach(CvmSimBus *bus, CvmSimEmc2101 *sensor) {
  static const CvmSimControl inputs[] = {{"temperature", "degC", -64, 127, 0}};
  CvmSimOptions *o;
  if (!sensor || cvm_sim_attach(bus, 0x4c, &sensor->device))
    return -1;
  o = &bus->options[0x4c];
  o->controls = inputs;
  o->count = 1;
  o->get = temperature;
  o->set = inject;
  return 0;
}
