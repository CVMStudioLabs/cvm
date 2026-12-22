/** @file Run the firmware endpoint against deterministic clock and bus pins. */
#include "endpoint.h"
#include "flash.h"
#include "io.h"
#include "session.h"
#include <stdlib.h>
static unsigned char bytes[STORAGE];
static Word led, now;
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
