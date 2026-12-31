/** @file Run the firmware endpoint against deterministic clock and bus pins. */
#include "endpoint.h"
#include "flash.h"
#include "io.h"
#include "session.h"
#include <stdlib.h>
static unsigned char bytes[STORAGE];
static Word led;
static uint64_t now;
static int scan_busy, scan_empty;
static int reading, missing, display_only;
static int aht_busy, aht_bad, aht_absent;
static uint64_t ready_at;
static int samples, expect_eco, dimmed;
static uint64_t previous_trigger;
const unsigned char *flash_base(void) { return bytes; }
void flash_erase(Word pos) { memset(bytes + pos, 255, SECTOR); }
void flash_write(Word pos, const unsigned char *p) {
  memcpy(bytes + pos, p, PAGE);
}
void io_init(void) { memset(bytes, 255, STORAGE); }
void io_clear(void) {
  delay_cancel();
  led = samples = dimmed = 0;
}
Word io_level(void) { return led; }
Word io_toggle(void) { return led ^= 1; }
Word io_millis(void) { return (Word)now; }
uint64_t io_now_us(void) { return now * 1000; }
void io_sleep_until(uint64_t target) { now = target / 1000; }

/** Advance virtual time without making USB tests wait in real time. */
static void finish_delay(void) {
  while (delay_pending())
    delay_idle(0);
}
void io_bus_reset(void) { reading = 0; }
int io_write(Word addr, const unsigned char *p, Word n, int more) {
  if (addr == 0x38) {
    if (more || n != 3 || p[0] != 0xac || p[1] != 0x33 || p[2])
      abort();
    if (aht_absent)
      return -1;
    if (expect_eco && samples) {
      Word interval = samples >= 6 ? 10085 : 2085;
      if (now - previous_trigger != interval || dimmed != (samples >= 6))
        abort();
    }
    previous_trigger = now;
    ready_at = now + 80;
    return 3;
  }
  if (expect_eco && addr == 0x3d && n == 3 && !*p && p[1] == 0x81) {
    if (samples != 6 || dimmed || p[2] != 16)
      abort();
    dimmed = 1;
  }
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
  if (addr == 0x38) {
    /* 50.0 percent RH and 25.0 C, including CRC. */
    static const unsigned char frame[] = {24, 128, 0, 6, 0, 0, 35};
    static const unsigned char cold[] = {24, 100, 123, 147, 249, 153, 234};
    if (!ready_at || now < ready_at || n != sizeof frame)
      abort();
    memcpy(p, ++samples % 5 == 0 ? cold : frame, n);
    if (aht_bad)
      p[6] ^= 1;
    if (aht_busy)
      p[0] |= 128;
    else
      ready_at = 0;
    return (int)n;
  }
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
int debug_wait(void *context) {
  (void)context;
  finish_delay();
  return 0;
}

int main(int argc, char **argv) {
  int c;
  scan_busy = argc > 1 && !strcmp(argv[1], "scan_busy");
  scan_empty = argc > 1 && !strcmp(argv[1], "scan_empty");
  missing = argc > 1 && !strcmp(argv[1], "missing");
  display_only = argc > 1 && !strcmp(argv[1], "oled_check");
  expect_eco = argc > 1 && !strcmp(argv[1], "aht_eco");
  aht_bad = argc > 1 && !strcmp(argv[1], "aht_bad");
  aht_busy = argc > 1 && !strcmp(argv[1], "aht_busy");
  aht_absent = argc > 1 && !strcmp(argv[1], "aht_absent");
  board_init();
  store_open(NULL, &store);
  while ((c = getchar()) != EOF) {
    if (c == 4)
      endpoint_disconnect();
    else
      endpoint_feed(c);
    tick();
    finish_delay();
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
