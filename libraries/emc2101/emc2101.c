#include <hal/i2c.h>
#include <sensors/emc2101.h>

#define EMC2101_ADDRESS 0x4c
#define PRODUCT_ID 0xfd
#define INTERNAL_TEMP 0x00

int emc2101_identify(void) {
  unsigned int id = i2c_read(EMC2101_ADDRESS, PRODUCT_ID);
  return id == 0x16 || id == 0x28;
}

int emc2101_temperature(void) {
  int sample = i2c_read(EMC2101_ADDRESS, INTERNAL_TEMP);
  return sample >= 128 ? sample - 256 : sample;
}
