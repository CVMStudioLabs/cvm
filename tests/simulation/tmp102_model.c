/** @file
 * @brief Independent wire-format and reset checks for the TMP102 model.
 */
#include "sim/tmp102.h"
#include <string.h>

int main(int argc, char **argv) {
  CvmSimBus bus;
  CvmSimTmp102 sensor;
  unsigned char data[3];
  Word done;
  if (argc != 2)
    return 2;
  cvm_sim_bus_init(&bus);
  if (cvm_sim_tmp102_attach(&bus, &sensor, -1))
    return 1;
  if (!strcmp(argv[1], "encoding")) {
    if (cvm_sim_transfer(&bus, 0, 0x48, 0, data, 2, &done) || done != 2 ||
        data[0] != 0xff || data[1] != 0xf0)
      return 1;
    return cvm_sim_set(&bus, 0x48, "temperature16", 401) ||
           cvm_sim_transfer(&bus, 0, 0x48, 0, data, 2, &done) ||
           data[0] != 0x19 || data[1] != 0x10;
  }
  if (!strcmp(argv[1], "invalid"))
    return !cvm_sim_set(&bus, 0x48, "temperature16", -641) ||
           !cvm_sim_set(&bus, 0x48, "temperature16", 2001) ||
           cvm_sim_transfer(&bus, 1, 0x48, 0, data, 2, &done) !=
               CVM_I2C_REJECTED ||
           cvm_sim_transfer(&bus, 0, 0x48, 1, data, 2, &done) !=
               CVM_I2C_REJECTED ||
           cvm_sim_transfer(&bus, 0, 0x48, 0, data, 3, &done) !=
               CVM_I2C_REJECTED ||
           done || sensor.sixteenths != -1;
  if (!strcmp(argv[1], "reset")) {
    if (cvm_sim_set(&bus, 0x48, "temperature16", 0) ||
        cvm_sim_set(&bus, 0x48, "online", 0))
      return 1;
    cvm_sim_bus_reset(&bus);
    return bus.driver.read(&bus, 0x48, 0, data) || data[0] != 255 ||
           sensor.sixteenths != -1;
  }
  return 2;
}
