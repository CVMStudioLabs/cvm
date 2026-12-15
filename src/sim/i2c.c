#include "i2c.h"

const CvmSimDevice *cvm_sim_find(const CvmSimBus *bus, Word address) {
  return bus && address < 128 ? bus->devices[address] : NULL;
}

int cvm_sim_attach(CvmSimBus *bus, Word address, const CvmSimDevice *device) {
  if (!bus || address < 8 || address > 0x77 || bus->devices[address] ||
      !device || !device->name || !device->name[0] ||
      (!device->read && !device->write))
    return -1;
  bus->devices[address] = device;
  return 0;
}

int cvm_sim_detach(CvmSimBus *bus, Word address) {
  if (!cvm_sim_find(bus, address))
    return -1;
  bus->devices[address] = NULL;
  return 0;
}

void cvm_sim_bus_reset(CvmSimBus *bus) {
  Word address;
  for (address = 8; address <= 0x77; ++address) {
    const CvmSimDevice *d = bus->devices[address];
    if (d && d->reset)
      d->reset(d->context);
  }
}

/* Validate the full guest words before narrowing the register index. */
static int read_byte(void *ctx, Word address, Word reg, unsigned char *value) {
  const CvmSimDevice *d = cvm_sim_find(ctx, address);
  if (!d || !d->read || reg > 255 || !value)
    return -1;
  return d->read(d->context, (unsigned char)reg, value);
}

static int write_byte(void *ctx, Word address, Word reg, unsigned char value) {
  const CvmSimDevice *d = cvm_sim_find(ctx, address);
  if (!d || !d->write || reg > 255)
    return -1;
  return d->write(d->context, (unsigned char)reg, value);
}

void cvm_sim_bus_init(CvmSimBus *bus) {
  static const CvmSimBus empty = {0};
  *bus = empty;
  bus->driver.context = bus;
  bus->driver.read = read_byte;
  bus->driver.write = write_byte;
}
