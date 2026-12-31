/** @file Exercise the firmware delay scheduler against a virtual SDK clock. */
#include "delay.h"
#include <string.h>

static uint64_t now;
static unsigned waits, reads;

/** Advance time only on explicit sleeps or simulated host work. */
uint64_t io_now_us(void) {
  ++reads;
  return now;
}

/** Record the absolute target requested by the monitor. */
void io_sleep_until(uint64_t target) {
  ++waits;
  now = target;
}

/** Each scenario starts with an unarmed timer. */
int main(int argc, char **argv) {
  unsigned i;
  if (argc != 2)
    return 2;
  if (!strcmp(argv[1], "zero")) {
    io_sleep(0);
    delay_idle(0);
    return waits || reads || delay_pending();
  }
  if (!strcmp(argv[1], "eco")) {
    io_sleep(10000);
    for (i = 0; i < 200; ++i) {
      if (!delay_pending())
        return 1;
      delay_idle(0);
    }
    return waits != 200 || now != 10000000 || delay_pending();
  }
  if (!strcmp(argv[1], "attach")) {
    io_sleep(85);
    delay_idle(0);
    if (now != 50000)
      return 1;
    delay_idle(1);
    if (now != 51000)
      return 1;
    now += 33500;
    delay_idle(1);
    return waits != 3 || now != 85000 || delay_pending();
  }
  if (!strcmp(argv[1], "cancel")) {
    io_sleep(10000);
    delay_idle(1);
    delay_cancel();
    delay_idle(1);
    if (delay_pending() || waits != 1)
      return 1;
    io_sleep(2);
    delay_idle(0);
    return now != 3000 || delay_pending();
  }
  if (!strcmp(argv[1], "late")) {
    io_sleep(5);
    now = 5010;
    delay_idle(1);
    return waits || delay_pending();
  }
  if (!strcmp(argv[1], "rollover")) {
    now = (uint64_t)0xffffffffUL * 1000;
    io_sleep(10);
    delay_idle(0);
    if (delay_pending() || now / 1000 != (uint64_t)0xffffffffUL + 10)
      return 1;
    io_sleep(0xffffffffUL);
    now += (uint64_t)0xffffffffUL * 1000 - 1;
    if (!delay_pending())
      return 1;
    delay_idle(0);
    return delay_pending() || waits != 2;
  }
  return 2;
}
