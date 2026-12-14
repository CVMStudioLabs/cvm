#ifndef CVM_HAL_GPIO_H
#define CVM_HAL_GPIO_H
#include <cvm_devices.h>
#define LED_GREEN 0x20u
#define GPIO_INPUT (*(volatile unsigned int *)CVM_GPIO_INPUT)
#define GPIO_OUTPUT (*(volatile unsigned int *)CVM_GPIO_OUTPUT)
static void gpio_set(unsigned int mask) { __cvm_native(CVM_GPIO_SET, mask); }
static void gpio_clear(unsigned int mask) {
  __cvm_native(CVM_GPIO_CLEAR, mask);
}
static unsigned int gpio_read(void) { return __cvm_native(CVM_GPIO_READ); }
#endif
