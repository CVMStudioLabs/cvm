#include "sim/emc2101.h"
#include "sim/ssd1306.h"
#include <string.h>

int main(int argc, char **argv) {
  CvmSimBus a, b;
  CvmSimOled left, right;
  CvmHal hal;
  Cvm vm = {0};
  Word args[4] = {0x50, 0, 1, 1}, result;
  CvmNative *read;
  unsigned char data[3] = {0xb7, 15, 0x17};
  Word done;
  if (argc != 2)
    return 2;
  cvm_sim_bus_init(&a);
  cvm_sim_bus_init(&b);
  if (cvm_sim_oled_attach(&a, &left) || cvm_sim_oled_attach(&b, &right))
    return 1;
  if (!strcmp(argv[1], "unavailable")) {
    cvm_hal_init(&hal);
    cvm_hal_transfers(&hal, &vm, NULL);
    read = &hal.services[CVM_I2C_RECEIVE];
    return read->call(&hal, args, &result) || result != CVM_I2C_UNAVAILABLE;
  }
  if (cvm_sim_transfer(&a, 1, 0x3c, 0, data, 3, &done) || done != 3)
    return 1;
  if (a.driver.write(&a, 0x3c, 0x40, 128) || cvm_sim_pixel(&left, 127, 63))
    return 1;
  if (a.driver.write(&a, 0x3c, 0, 0xaf) || !cvm_sim_pixel(&left, 127, 63))
    return 1;
  if (!strcmp(argv[1], "contrast")) {
    unsigned char dim[] = {0x81, 16};
    if (cvm_sim_transfer(&a, 1, 0x3c, 0, dim, 2, &done) || done != 2 ||
        left.contrast != 16 || right.contrast != 127 ||
        !cvm_sim_pixel(&left, 127, 63) || left.column != 0)
      return 1;
    if (cvm_sim_transfer(&a, 1, 0x3c, 0, dim, 1, &done) != CVM_I2C_REJECTED ||
        left.contrast != 16)
      return 1;
    cvm_sim_bus_reset(&a);
    return left.contrast != 127;
  }
  if (!strcmp(argv[1], "isolation")) {
    cvm_sim_bus_reset(&b);
    return right.ram[7][127] || !cvm_sim_pixel(&left, 127, 63);
  }
  if (!strcmp(argv[1], "reset")) {
    cvm_sim_bus_reset(&a);
    return left.ram[7][127] || left.enabled || left.page || left.column;
  }
  if (!strcmp(argv[1], "bounds")) {
    return !a.driver.write(&a, 0x3c, 0, 0xb8) ||
           !a.driver.write(&a, 0x3c, 1, 0) || cvm_sim_pixel(&left, 128, 0) ||
           cvm_sim_pixel(&left, 0, 64);
  }
  return 2;
}
