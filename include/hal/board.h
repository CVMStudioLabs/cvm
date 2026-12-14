#ifndef CVM_HAL_BOARD_H
#define CVM_HAL_BOARD_H
#include <cvm_devices.h>

static unsigned int hal_version(void) {
  return __cvm_native(CVM_HAL_VERSION);
}
static int hal_available(unsigned int service, unsigned int device) {
  return __cvm_native(CVM_HAL_AVAILABLE, service, device);
}
static int gpio_toggle(unsigned int device) {
  return __cvm_native(CVM_GPIO_TOGGLE, device);
}
static int gpio_get(unsigned int device) {
  return __cvm_native(CVM_GPIO_GET, device);
}
#endif
