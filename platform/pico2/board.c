/** @file Guest-visible services on Pico 2. */
#include "hal/hal.h"
#include "io.h"
#include "cvm_stream.h"
#include "session.h"
static CvmHal hal;
void reset_devices(void) { io_clear(); }

static int toggle(void *ctx, Word line, Word *level) {
  (void)ctx;
  (void)line;
  *level = io_toggle();
  return 0;
}
static int get_level(void *ctx, Word line, Word *level) {
  (void)ctx;
  (void)line;
  *level = io_level();
  return 0;
}
static int millis(void *ctx, Word *now) {
  (void)ctx;
  *now = io_millis();
  return 0;
}

/** Yield the guest until its wakeup time. USB remains serviceable. */
static int delay(void *ctx, Word duration, Word *now) {
  millis(ctx, now);
  *now += duration;
  io_sleep(duration);
  return 0;
}
/** The guest driver supplies the register or OLED control byte. */
static unsigned transfer_bytes(void *ctx, int sending, Word addr, Word reg,
                               unsigned char *data, Word count, Word *done) {
  unsigned char buf[CVM_I2C_MAX + 1];
  int rc;
  (void)ctx;
  *done = 0;
  if (reg > 255)
    return CVM_I2C_RANGE;
  /* At 0x38 permit only an AHT30 trigger and a direct seven-byte read.
     A receive selector of zero is local to the HAL, never sent on SDA. */
  if (addr == 0x38) {
    if (sending && reg == 0xac && count == 2 && data[0] == 0x33 && !data[1]) {
      static const unsigned char trigger[] = {0xac, 0x33, 0};
      rc = io_write(addr, trigger, sizeof trigger, 0);
      if (rc > 0)
        --rc;
    } else if (!sending && !reg && count == 7)
      rc = io_read(addr, data, count);
    else
      return CVM_I2C_REJECTED;
  } else {
    if (addr != 0x48 && addr != 0x3c && addr != 0x3d)
      return CVM_I2C_REJECTED;
    buf[0] = (unsigned char)reg;
    if (sending)
      memcpy(buf + 1, data, count);
    rc = io_write(addr, buf, sending ? count + 1 : 1, !sending);
    if (!sending && rc == 1)
      rc = io_read(addr, data, count);
    else if (sending && rc > 0)
      --rc;
  }
  if (rc < 0) {
    /* Clear a pending repeated START after a missing register device. */
    io_bus_reset();
    return rc == IO_TIMEOUT ? CVM_I2C_TIMEOUT : CVM_I2C_ABSENT;
  }
  *done = (Word)rc;
  return *done == count ? CVM_I2C_OK : CVM_I2C_REJECTED;
}

/** Single-register and buffered transfers share the same restrictions. */
static int write_byte(void *ctx, Word address, Word reg, unsigned char value) {
  Word done;
  return transfer_bytes(ctx, 1, address, reg, &value, 1, &done) != CVM_I2C_OK;
}
static int read_byte(void *ctx, Word address, Word reg, unsigned char *value) {
  Word done;
  return transfer_bytes(ctx, 0, address, reg, value, 1, &done) != CVM_I2C_OK;
}
/** The shared formatter references fputc, even for a numeric PRINT.
 * Only console streams exist on this target. No paths are dereferenced. */
static int console_stream(void *ctx, const Word *args, Word *result) {
  (void)ctx;
  *result = (Word)-1;
  if (args[0] == CVM_FLUSH &&
      (args[1] == 1 || args[1] == 2 || args[1] == (Word)-1))
    *result = 0;
  if (args[0] == CVM_PUTC && (args[1] == 1 || args[1] == 2) && vm.output)
    *result = (Word)vm.output((int)(args[2] & 255), vm.context);
  return 0;
}

/** Stop the guest only. BASIC bounds failures use abort() through CVM_EXIT. */
static int guest_exit(void *ctx, const Word *args, Word *result) {
  (void)ctx;
  *result = args[0];
  return CVM_NATIVE_HALT;
}

void board_init(void) {
  static const CvmPin led[] = {{CVM_LED_USER, CVM_GPIO_TOGGLE, 25, 0},
                               {CVM_LED_USER, CVM_GPIO_GET, 25, 0}};
  static const CvmBoard board = {NULL, led, 2, toggle, get_level};
  static const CvmTimer timer = {NULL, millis, delay};
  static const CvmI2c bus = {NULL, write_byte, read_byte};
  io_init();
  cvm_hal_init(&hal);
  hal.services[CVM_EXIT].call = guest_exit;
  hal.services[CVM_EXIT].arity = 1;
  hal.services[CVM_FILE].call = console_stream;
  hal.services[CVM_FILE].arity = 4;
  cvm_hal_board(&hal, &board);
  cvm_hal_timer(&hal, &timer);
  cvm_hal_i2c(&hal, &bus);
  cvm_hal_transfers(&hal, &vm, transfer_bytes);
  cvm_hal_fixed(&hal, &vm);
  cvm_hal_float(&hal, &vm);
  host = &hal.host;
}
