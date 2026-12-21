/** @file Guest-visible services on Pico 2. */
#include "hal/hal.h"
#include "io.h"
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
void board_init(void) {
  static const CvmPin led[] = {{CVM_LED_USER, CVM_GPIO_TOGGLE, 25, 0},
                               {CVM_LED_USER, CVM_GPIO_GET, 25, 0}};
  static const CvmBoard board = {NULL, led, 2, toggle, get_level};
  static const CvmTimer timer = {NULL, millis, delay};
  static const CvmI2c bus = {NULL, write_byte, read_byte};
  io_init();
  cvm_hal_init(&hal);
  cvm_hal_board(&hal, &board);
  cvm_hal_timer(&hal, &timer);
  cvm_hal_i2c(&hal, &bus);
  cvm_hal_transfers(&hal, &vm, transfer_bytes);
  cvm_hal_fixed(&hal, &vm);
  cvm_hal_float(&hal, &vm);
  host = &hal.host;
}
