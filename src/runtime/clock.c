#include <cvm_devices.h>
#include <time.h>

time_t time(time_t *dest) {
  time_t now = __cvm_native(CVM_TIME, 0);
  if (dest)
    *dest = now;
  return now;
}

clock_t clock(void) { return __cvm_native(CVM_TIME, 1); }
