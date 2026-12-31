/** @file Pico 2 guest timer and clock boundary for host tests. */
#ifndef CVM_PICO_DELAY_H
#define CVM_PICO_DELAY_H
#include "cvm.h"
#include <stdint.h>

/** Monotonic microseconds since boot, independent of guest millis rollover. */
uint64_t io_now_us(void);
/** Yield the processor to the SDK until this absolute time. */
void io_sleep_until(uint64_t target);
/** Schedule a guest delay without blocking the current VM instruction. */
void io_sleep(Word duration);
void delay_cancel(void);
int delay_pending(void);
/** Sleep for at most one service interval, never past the requested deadline. */
void delay_idle(int connected);
#endif
