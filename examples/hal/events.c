/* In cvmdbg, use "event 1 2 65" before continuing to print A. */
#include <hal/board.h>
#include <hal/events.h>
#include <stdio.h>

int main(void) {
  CvmEvent event;
  if (!hal_available(CVM_EVENT_POLL, CVM_DEFAULT_DEVICE))
    return 1;
  while (event_poll(&event)) {
    if (event.kind == 1 && event.source == CVM_BUTTON_USER)
      putchar(event.value);
  }
  return 0;
}
