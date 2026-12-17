#include "i2c.h"
#include <string.h>

const char *cvm_sim_version(void) { return CVM_VERSION; }

const CvmSimDevice *cvm_sim_find(const CvmSimBus *bus, Word address) {
  return bus && address < 128 ? bus->devices[address] : NULL;
}

int cvm_sim_attach(CvmSimBus *bus, Word address, const CvmSimDevice *device) {
  if (!bus || address < 8 || address > 0x77 || bus->devices[address] ||
      !device || !device->name || !device->name[0] ||
      (!device->read && !device->write))
    return -1;
  {
    static const CvmSimOptions defaults = {0};
    bus->options[address] = defaults;
  }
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
    bus->options[address].offline = bus->options[address].timeout = 0;
    if (d && d->reset)
      d->reset(d->context);
  }
}

/* Validate the full guest words before narrowing the register index. */
static int read_byte(void *ctx, Word address, Word reg, unsigned char *value) {
  const CvmSimDevice *d = cvm_sim_find(ctx, address);
  if (!d || ((CvmSimBus *)ctx)->options[address].offline ||
      ((CvmSimBus *)ctx)->options[address].timeout || !d->read || reg > 255 ||
      !value)
    return -1;
  return d->read(d->context, (unsigned char)reg, value);
}

static int write_byte(void *ctx, Word address, Word reg, unsigned char value) {
  const CvmSimDevice *d = cvm_sim_find(ctx, address);
  if (!d || ((CvmSimBus *)ctx)->options[address].offline ||
      ((CvmSimBus *)ctx)->options[address].timeout || !d->write || reg > 255)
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

int cvm_sim_control(const CvmSimBus *bus, Word address, unsigned index,
                    CvmSimControl *out) {
  const CvmSimDevice *d = cvm_sim_find(bus, address);
  const CvmSimOptions *o;
  if (!d || !out)
    return -1;
  o = &bus->options[address];
  if (index < 2) {
    out->name = index ? "timeout" : "online";
    out->unit = "bool";
    out->minimum = 0;
    out->maximum = 1;
    out->value = index ? o->timeout : !o->offline;
  } else {
    index -= 2;
    if (index >= o->count || !o->get || !o->controls)
      return -1;
    *out = o->controls[index];
    out->value = o->get(d->context, index);
  }
  return 0;
}
int cvm_sim_set(CvmSimBus *bus, Word address, const char *name, int value) {
  CvmSimControl c;
  unsigned index;
  if (!name)
    return -1;
  for (index = 0; !cvm_sim_control(bus, address, index, &c); index++) {
    CvmSimOptions *o = &bus->options[address];
    if (strcmp(name, c.name))
      continue;
    if (value < c.minimum || value > c.maximum)
      return -1;
    if (!index)
      o->offline = !value;
    else if (index == 1)
      o->timeout = (unsigned char)value;
    else
      return o->set ? o->set(bus->devices[address]->context, index - 2, value)
                    : -1;
    return 0;
  }
  return -1;
}

/** Simple register devices auto-increment. Stream devices override the
 * transfer hook to see a whole command or data packet at once. */
unsigned cvm_sim_transfer(void *context, int sending, Word address, Word reg,
                          unsigned char *data, Word count, Word *done) {
  CvmSimBus *bus = context;
  const CvmSimDevice *d = cvm_sim_find(bus, address);
  CvmSimOptions *o;
  if (!done)
    return CVM_I2C_RANGE;
  *done = 0;
  if (!d)
    return CVM_I2C_ABSENT;
  o = &bus->options[address];
  if (o->offline)
    return CVM_I2C_ABSENT;
  if (o->timeout)
    return CVM_I2C_TIMEOUT;
  if (!data || !count || count > CVM_I2C_MAX || reg > 255)
    return CVM_I2C_RANGE;
  if (o->transfer)
    return o->transfer(d->context, sending, address, reg, data, count, done);
  for (; *done < count; ++*done) {
    if (reg + *done > 255)
      return CVM_I2C_REJECTED;
    if (sending ? write_byte(bus, address, reg + *done, data[*done])
                : read_byte(bus, address, reg + *done, data + *done))
      return CVM_I2C_REJECTED;
  }
  return CVM_I2C_OK;
}
