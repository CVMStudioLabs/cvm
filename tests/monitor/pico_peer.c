/** @file Run the firmware endpoint against deterministic clock and bus pins. */
#include "endpoint.h"
#include "flash.h"
#include "io.h"
#include "session.h"
#include <stdlib.h>
static unsigned char bytes[STORAGE];
static Word led, now;
static int scan_busy, scan_empty;
static int reading, missing, display_only;
const unsigned char *flash_base(void) { return bytes; }
void flash_erase(Word pos) { memset(bytes + pos, 255, SECTOR); }
void flash_write(Word pos, const unsigned char *p) {
  memcpy(bytes + pos, p, PAGE);
}
void io_init(void) { memset(bytes, 255, STORAGE); }
void io_clear(void) { led = 0; }
Word io_level(void) { return led; }
Word io_toggle(void) { return led ^= 1; }
Word io_millis(void) { return now; }
void io_sleep(Word duration) { now += duration; }
int delay_pending(void) { return 0; }
void io_bus_reset(void) { reading = 0; }
int io_write(Word addr, const unsigned char *p, Word n, int more) {
  if (addr == 0x48 && display_only)
    abort();
  if (addr == 0x48 && missing)
    return -1;
  if (addr == 0x48 && more && n == 1 && !*p)
    reading = 1;
  else if (addr != 0x3d || more || n < 2 || (*p && *p != 0x40))
    abort();
  return (int)n;
}
int io_read(Word addr, unsigned char *p, Word n) {
  if (!reading || addr != 0x48 || n != 2)
    abort();
  reading = 0;
  p[0] = 25;
  p[1] = 0;
  return 2;
}

int debug_read(void *context) { (void)context; return getchar(); }
int debug_write(int c, void *context) { (void)context; return putchar(c); }
int debug_flush(void *context) { (void)context; return fflush(stdout); }
int debug_wait(void *context) { (void)context; return 0; }

int main(int argc, char **argv) {
  int c;
  scan_busy = argc > 1 && !strcmp(argv[1], "scan_busy");
  scan_empty = argc > 1 && !strcmp(argv[1], "scan_empty");
  missing = argc > 1 && !strcmp(argv[1], "missing");
  display_only = argc > 1 && !strcmp(argv[1], "oled_check");
  board_init();
  store_open(NULL, &store);
  while ((c = getchar()) != EOF) {
    if (c == 4)
      endpoint_disconnect();
    else
      endpoint_feed(c);
    tick();
    fflush(stdout);
  }
  return 0;
}

/** Emulate only the target ACK bit. Reject a data byte, R/W=1 or a
 * reserved, repeated or skipped address at the wire boundary. */
static unsigned bits, device, next_address;
static int scanning, scl, sda, started;
void scan_begin(void) {
  if (scanning)
    abort();
  scanning = scl = sda = 1;
  started = 0;
  next_address = 8;
}
int scan_clock(int release) {
  if (!scanning)
    abort();
  if (scan_busy && release)
    return 0;
  if (release && !scl && started) {
    ++bits;
    if (bits <= 8)
      device = 2 * device + sda;
    else if (bits == 9 && (!sda || device != 2 * next_address))
      abort();
    else if (bits > 10)
      abort();
  }
  return scl = release;
}
int scan_data(int release) {
  if (!scanning)
    abort();
  if (scl && sda && !release) {
    started = 1;
    device = bits = 0;
  } else if (scl && !sda && release) {
    if (!started || bits != 10)
      abort();
    ++next_address;
    started = 0;
  }
  sda = release;
  if (scl && started && bits == 9 && !scan_empty &&
      (next_address == 0x3d || next_address == 0x48 || next_address == 0x72))
    return 0;
  return sda;
}
void scan_end(void) {
  if (!scanning || (!scan_busy && (started || next_address != 120)))
    abort();
  scanning = 0;
}
