#include "cells.h"
#include "hal/hal.h"

static CvmHal hal;
static Word bits;
static int flip(void *ctx, Word line, Word *level) {
  Word *value = ctx;
  *value ^= line;
  *level = *value & line;
  return 0;
}

static void setup(void) {
  cvm_hal_init(&hal);
  bindings = &hal.host;
  cell(ENTER, 2, 0, 0);
}
static void toggle(Word id) {
  cell(IMM, 0, id, 0);
  cell(PUSH, 0, 0, 0);
  cell(NATIVE, 1, CVM_GPIO_TOGGLE, 1);
  cell(RET, 1, 0, 0);
}

CASE(version) {
  setup();
  cell(NATIVE, 0, CVM_HAL_VERSION, 0);
  cell(RET, 0, 0, 0);
  OK2(0x10000U);
  return 0;
}
CASE(sparse_table) {
  setup();
  CHECK(cvm_hal_available(&hal, CVM_HAL_VERSION, CVM_DEFAULT_DEVICE));
  CHECK(cvm_hal_available(&hal, CVM_HAL_AVAILABLE, CVM_DEFAULT_DEVICE));
  CHECK(!cvm_hal_available(&hal, CVM_HAL_VERSION, CVM_LED_GREEN));
  CHECK(!cvm_hal_available(&hal, CVM_SPI_TRANSFER, CVM_DEFAULT_DEVICE));
  CHECK(!cvm_hal_available(&hal, 11, CVM_DEFAULT_DEVICE));
  CHECK(!cvm_hal_available(&hal, 12, CVM_DEFAULT_DEVICE));
  CHECK(!cvm_hal_available(&hal, (Word)-1, CVM_DEFAULT_DEVICE));
  return 0;
}
static const CvmPin led = {CVM_LED_GREEN, CVM_GPIO_TOGGLE, 8, 1};
static const CvmBoard board = {&bits, &led, 1, flip, NULL};

CASE(active_low) {
  setup();
  CHECK(!cvm_hal_board(&hal, &board));
  bits = 10;
  toggle(CVM_LED_GREEN);
  OK2(1);
  CHECK(bits == 2);
  return 0;
}
CASE(denied_device) {
  setup();
  CHECK(!cvm_hal_board(&hal, &board));
  toggle(CVM_BUTTON_USER);
  FAIL2("native call failed");
  CHECK(!bits);
  return 0;
}
CASE(detach) {
  setup();
  CHECK(!cvm_hal_board(&hal, &board));
  CHECK(cvm_hal_available(&hal, CVM_GPIO_TOGGLE, CVM_LED_GREEN));
  CHECK(!cvm_hal_board(&hal, NULL));
  CHECK(!cvm_hal_available(&hal, CVM_GPIO_TOGGLE, CVM_LED_GREEN));
  toggle(CVM_LED_GREEN);
  FAIL2("unbound native function");
  return 0;
}
CASE(duplicate) {
  static const CvmPin pins[] = {{1, CVM_GPIO_TOGGLE, 4, 0},
                                {1, CVM_GPIO_TOGGLE, 16, 0}};
  CvmBoard bad = board;
  setup();
  CHECK(!cvm_hal_board(&hal, &board));
  bad.pins = pins;
  bad.count = 2;
  CHECK(cvm_hal_board(&hal, &bad) != 0);
  toggle(CVM_LED_GREEN);
  OK2(0);
  CHECK(bits == 8);
  return 0;
}
CASE(invalid_map) {
  CvmBoard bad = board;
  CvmPin pin = led;
  setup();
  bad.toggle = NULL;
  CHECK(cvm_hal_board(&hal, &bad) != 0);
  bad = board;
  bad.pins = NULL;
  CHECK(cvm_hal_board(&hal, &bad) != 0);
  bad.pins = &pin;
  pin.device = CVM_DEFAULT_DEVICE;
  CHECK(cvm_hal_board(&hal, &bad) != 0);
  pin = led;
  pin.service = CVM_UART_WRITE;
  CHECK(cvm_hal_board(&hal, &bad) != 0);
  CHECK(!hal.board);
  return 0;
}
