/** @file Timed processor idle while a Pico 2 guest waits. */
#include "delay.h"

static uint64_t deadline;

/** Keep a single absolute deadline even across USB activity and late wakes. */
void io_sleep(Word duration) {
  deadline = duration ? io_now_us() + (uint64_t)duration * 1000 : 0;
}

/** Stop, reset and disconnect must not delay the next guest. */
void delay_cancel(void) { deadline = 0; }

/** Called in the VM dispatch loop. Avoid timer accesses on the normal path. */
int delay_pending(void) {
  if (deadline && io_now_us() >= deadline)
    delay_cancel();
  return deadline != 0;
}

/** Recheck CDC attachment every 50 ms unattended and commands every 1 ms
 * while connected. USB interrupts remain enabled during SDK sleep. */
void delay_idle(int connected) {
  uint64_t now, next;
  if (!deadline)
    return;
  now = io_now_us();
  if (now >= deadline) {
    delay_cancel();
    return;
  }
  next = now + (connected ? 1000 : 50000);
  io_sleep_until(next < deadline ? next : deadline);
}
