/** @file USB CDC monitor. A plain terminal and MON1 share one connection. */
#include "endpoint.h"
#include "io.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include "session.h"
int main(void) {
  int connected = 0;
  stdio_init_all();
  board_init();
  store_open(NULL, &store);
  if (store.boot) {
    absolute_time_t until = make_timeout_time_ms(3000);
    while (!stdio_usb_connected() && !time_reached(until))
      tight_loop_contents();
    if (!stdio_usb_connected())
      start_guest(store.slots[store.boot - 1].name);
  }
  for (;;) {
    if (stdio_usb_connected()) {
      int i;
      connected = 1;
      for (i = 0; i < 64; ++i) {
        int c = getchar_timeout_us(0);
        if (c < 0)
          break;
        endpoint_feed(c);
        if (c == '\n' || c == '\r') {
          stdio_flush();
          break;
        }
      }
    } else if (connected) {
      connected = 0;
      endpoint_disconnect();
    }
    tick();
    tight_loop_contents();
  }
}
