#include "hal.h"

void cvm_hal_init(CvmHal *hal) {
  static const CvmHal empty = {0};
  *hal = empty;
  hal->host.context = hal;
  hal->host.natives = hal->services;
  hal->host.native_count = sizeof hal->services / sizeof hal->services[0];
}
