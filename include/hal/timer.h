#ifndef CVM_HAL_TIMER_H
#define CVM_HAL_TIMER_H
#include <cvm_devices.h>

static unsigned int millis(void) { return __cvm_native(CVM_MILLIS); }
static void delay_ms(unsigned int ms) { __cvm_native(CVM_DELAY_MS, ms); }
#endif
