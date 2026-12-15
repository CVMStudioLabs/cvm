/* A separate write-only device exercises the public model interface. */
#include "sim/emc2101.h"
#include <string.h>

static int latch(void *context, unsigned char reg, unsigned char value) {
  if (reg != 7)
    return -1;
  *(unsigned char *)context = value;
  return 0;
}

int main(int argc, char **argv) {
  CvmSimBus a, b;
  CvmSimEmc2101 first, second;
  unsigned char byte = 0, stored = 0;
  CvmSimDevice output = {"latch", NULL, NULL, latch, NULL};
  CvmI2c *bus = &a.driver;
  output.context = &stored;
  cvm_sim_bus_init(&a);
  cvm_sim_bus_init(&b);
  if (argc != 2 || cvm_sim_emc2101_init(&first, -1) ||
      cvm_sim_emc2101_init(&second, 30) ||
      cvm_sim_attach(&a, 0x4c, &first.device))
    return 1;
  if (!strcmp(argv[1], "collision"))
    return !cvm_sim_attach(&a, 0x4c, &second.device) ||
           cvm_sim_find(&a, 0x4c) != &first.device;
  if (!strcmp(argv[1], "invalid"))
    return !cvm_sim_attach(&a, 7, &output) ||
           !cvm_sim_attach(&a, 0x78, &output) ||
           !cvm_sim_attach(&a, 0x40, NULL) ||
           !bus->read(bus->context, (Word)-1, 0, &byte) ||
           !bus->read(bus->context, 0x4c, 256, &byte) ||
           !bus->read(bus->context, 0x4c, 1, &byte);
  if (!strcmp(argv[1], "direction"))
    return cvm_sim_attach(&a, 0x51, &output) ||
           bus->write(bus->context, 0x51, 7, 42) || stored != 42 ||
           !bus->write(bus->context, 0x51, 263, 1) ||
           !bus->read(bus->context, 0x51, 7, &byte) ||
           !bus->write(bus->context, 0x4c, 0, 42);
  if (!strcmp(argv[1], "detach"))
    return cvm_sim_detach(&a, 0x4c) || !cvm_sim_detach(&a, 0x4c) ||
           !bus->read(bus->context, 0x4c, 0, &byte) ||
           cvm_sim_attach(&a, 0x4c, &second.device) ||
           bus->read(bus->context, 0x4c, 0, &byte) || byte != 30;
  if (!strcmp(argv[1], "isolation")) {
    if (cvm_sim_attach(&b, 0x4c, &second.device) ||
        cvm_sim_emc2101_set(&first, 5) || cvm_sim_emc2101_set(&second, 10) ||
        !cvm_sim_emc2101_set(&second, 128))
      return 1;
    cvm_sim_bus_reset(&a);
    return bus->read(bus->context, 0x4c, 0, &byte) || byte != 255 ||
           b.driver.read(b.driver.context, 0x4c, 0, &byte) || byte != 10;
  }
  return 2;
}
