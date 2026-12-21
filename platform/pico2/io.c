/** @file Single-core RP2350 hardware bindings for the non-wireless Pico 2. */
#include "io.h"
#include "flash.h"
#include "hardware/flash.h"
#include "hardware/i2c.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"

#define START (PICO_FLASH_SIZE_BYTES - STORAGE)
#define LED PICO_DEFAULT_LED_PIN
#define TIMEOUT_US 25000
static uint64_t deadline;

extern char __flash_binary_end;

const unsigned char *flash_base(void) {
  return (uintptr_t)&__flash_binary_end <= XIP_BASE + START
             ? (const unsigned char *)(XIP_BASE + START)
             : NULL;
}

/** Core 1 stays parked. No ISR may fetch instructions while XIP is off. */
void flash_erase(Word offset) {
  uint32_t saved = save_and_disable_interrupts();
  flash_range_erase(START + offset, FLASH_SECTOR_SIZE);
  restore_interrupts(saved);
}
void flash_write(Word offset, const unsigned char *page) {
  uint32_t saved = save_and_disable_interrupts();
  flash_range_program(START + offset, page, FLASH_PAGE_SIZE);
  restore_interrupts(saved);
}

Word io_level(void) { return gpio_get_out_level(LED); }
Word io_toggle(void) {
  gpio_xor_mask(1u << LED);
  return gpio_get_out_level(LED);
}
Word io_millis(void) { return to_ms_since_boot(get_absolute_time()); }
void io_sleep(Word duration) {
  deadline = time_us_64() + (uint64_t)duration * 1000;
}
int delay_pending(void) {
  if (deadline && time_us_64() >= deadline)
    deadline = 0;
  return deadline != 0;
}
void io_clear(void) {
  deadline = 0;
  gpio_put(LED, 0);
}

void io_bus_reset(void) {
  i2c_deinit(i2c0);
  i2c_init(i2c0, 100000);
}
int io_write(Word addr, const unsigned char *data, Word count, int more) {
  int rc = i2c_write_timeout_us(i2c0, addr, data, count, more, TIMEOUT_US);
  return rc == PICO_ERROR_TIMEOUT ? IO_TIMEOUT : rc;
}
int io_read(Word addr, unsigned char *data, Word count) {
  int rc = i2c_read_timeout_us(i2c0, addr, data, count, false, TIMEOUT_US);
  return rc == PICO_ERROR_TIMEOUT ? IO_TIMEOUT : rc;
}
void io_init(void) {
  gpio_init(LED);
  gpio_set_dir(LED, GPIO_OUT);
  io_clear();
  i2c_init(i2c0, 100000);
  gpio_set_function(PICO_DEFAULT_I2C_SDA_PIN, GPIO_FUNC_I2C);
  gpio_set_function(PICO_DEFAULT_I2C_SCL_PIN, GPIO_FUNC_I2C);
  gpio_pull_up(PICO_DEFAULT_I2C_SDA_PIN);
  gpio_pull_up(PICO_DEFAULT_I2C_SCL_PIN);
}
