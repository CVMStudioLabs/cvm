#ifndef CVM_HAL_EVENTS_H
#define CVM_HAL_EVENTS_H
#include <cvm_devices.h>

typedef struct {
  unsigned int kind, source, value, timestamp_ms;
} CvmEvent;

/* Returns one on delivery, zero if empty. */
static int event_poll(CvmEvent *event) {
  return __cvm_native(CVM_EVENT_POLL, event);
}
#endif
