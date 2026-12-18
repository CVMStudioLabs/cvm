#include "../../include/cvm_fixed_ops.h"
#include "fp_ops.h"
#include "hal/hal.h"
#include "cells.h"

typedef struct {
  unsigned char bytes[4];
  unsigned int used;
} Port;

static int send_byte(void *ctx, unsigned char byte) {
  Port *p = ctx;
  if (p->used == sizeof p->bytes)
    return 1;
  p->bytes[p->used++] = byte;
  return 0;
}

static int receive_byte(void *ctx, unsigned char *byte) {
  Port *p = ctx;
  if (p->used == sizeof p->bytes)
    return 1;
  *byte = p->bytes[p->used++];
  return 0;
}

static CvmHal hal;
static CvmUart uart;
static Port port;
static CvmBufferConsole buffer;
static unsigned char captured[4];

static void setup(void) {
  cvm_hal_init(&hal);
  uart.context = &port;
  uart.transmit = send_byte;
  uart.receive = receive_byte;
  cvm_hal_uart(&hal, &uart);
  bindings = &hal.host;
  buffer.output = captured;
  buffer.capacity = sizeof captured;
}

CASE(buffer_binary) {
  static const unsigned char input[] = {0, 255};
  setup();
  buffer.input = input;
  buffer.length = sizeof input;
  cvm_console_buffer(&vm, &buffer);
  ENTER4();
  emit(IN, 0, 0, 0);
  emit(OUT, 1, 0, 0);
  emit(IN, 0, 0, 0);
  emit(OUT, 1, 0, 0);
  emit(IN, 0, 0, 0);
  RET_R(0);
  RESULT(-1);
  CHECK(buffer.position == 2 && buffer.used == 2);
  CHECK(!memcmp(input, captured, 2));
  return 0;
}

CASE(buffer_full) {
  setup();
  buffer.capacity = 1;
  cvm_console_buffer(&vm, &buffer);
  ENTER4();
  memcpy(memory + 61, "xy", 3);
  IMM_R(1, 61);
  emit(PUTS, 0, 1, 0);
  RET_R(0);
  RESULT(-1);
  CHECK(buffer.used == 1 && captured[0] == 'x' && !captured[1]);
  return 0;
}

CASE(uart_input) {
  setup();
  port.bytes[0] = 255;
  cvm_console_uart(&vm, &uart);
  ENTER4();
  emit(IN, 0, 0, 0);
  RET_R(0);
  RESULT(255);
  CHECK(port.used == 1);
  return 0;
}

CASE(uart_eof) {
  setup();
  port.used = sizeof port.bytes;
  cvm_console_uart(&vm, &uart);
  ENTER4();
  emit(IN, 0, 0, 0);
  RET_R(0);
  RESULT(-1);
  return 0;
}

CASE(uart_output_failure) {
  setup();
  port.used = sizeof port.bytes;
  cvm_console_uart(&vm, &uart);
  ENTER4();
  emit(OUT, 0, 1, 0);
  RET_R(0);
  RESULT(-1);
  return 0;
}

static void mixed_output(void) {
  cell(ENTER, 2, 0, 0);
  cell(IMM, 0, 'C', 0);
  cell(OUT, 1, 0, 0);
  cell(IMM, 0, 255, 0);
  cell(PUSH, 0, 0, 0);
  cell(NATIVE, 1, CVM_UART_WRITE, 1);
  cell(RET, 1, 0, 0);
}

CASE(uart_shared) {
  setup();
  cvm_console_uart(&vm, &uart);
  mixed_output();
  OK2(255);
  CHECK(port.used == 2 && port.bytes[0] == 'C' && port.bytes[1] == 255);
  return 0;
}

CASE(uart_separate) {
  setup();
  cvm_console_buffer(&vm, &buffer);
  mixed_output();
  OK2(255);
  CHECK(buffer.used == 1 && captured[0] == 'C');
  CHECK(port.used == 1 && port.bytes[0] == 255);
  return 0;
}

CASE(uart_native_failure) {
  setup();
  port.used = sizeof port.bytes;
  cvm_console_buffer(&vm, &buffer);
  mixed_output();
  FAIL2("native call failed");
  CHECK(buffer.used == 1);
  return 0;
}

CASE(console_only) {
  setup();
  cvm_console_uart(&vm, &uart);
  cvm_hal_uart(&hal, NULL);
  mixed_output();
  FAIL2("unbound native function");
  CHECK(port.used == 1 && port.bytes[0] == 'C');
  return 0;
}

CASE(detach) {
  setup();
  cvm_console_uart(&vm, &uart);
  cvm_console_attach(&vm, NULL);
  ENTER4();
  emit(OUT, 0, 1, 0);
  RET_R(0);
  RESULT(-1);
  CHECK(!vm.input && !vm.output && !vm.context && !port.used);
  return 0;
}

CASE(isolation) {
  CvmHal other;
  Port second = {{0}, 0};
  CvmUart driver;
  Word input = 0x1234, result = 0;
  setup();
  cvm_hal_init(&other);
  driver = uart;
  driver.context = &second;
  cvm_hal_uart(&other, &driver);
  CHECK(other.services[CVM_UART_WRITE].call(other.host.context, &input,
                                            &result) == 0);
  CHECK(result == 0x34 && second.used == 1 && second.bytes[0] == 0x34);
  CHECK(port.used == 0);
  cvm_hal_init(&other);
  CHECK(!other.services[CVM_UART_WRITE].call);
  CHECK(hal.services[CVM_UART_WRITE].call != NULL);
  return 0;
}

CASE(partial_driver) {
  CvmUart input_only = {0};
  setup();
  input_only.context = &port;
  input_only.receive = receive_byte;
  cvm_hal_uart(&hal, &input_only);
  cvm_console_uart(&vm, &input_only);
  CHECK(vm.input && !vm.output);
  CHECK(!hal.services[CVM_UART_WRITE].call);
  mixed_output();
  FAIL2("unbound native function");
  return 0;
}


CASE(float_binding) {
  setup();
  CHECK(!hal.services[CVM_FLOAT_OP].call);
#ifdef CVM_NO_FLOAT
  CHECK(cvm_hal_float(&hal, &vm) != 0);
#else
  CHECK(cvm_hal_float(&hal, &vm) == 0);
  CHECK(hal.services[CVM_FLOAT_OP].call);
  CHECK(hal.services[CVM_FLOAT_OP].arity == 4);
#endif
  CHECK(cvm_hal_float(&hal, NULL) == 0);
  CHECK(!hal.services[CVM_FLOAT_OP].call);
  return 0;
}

CASE(float_words) {
  Word args[4] = {FP_ADD, 0x3fc00000u, 0x40000000u, 0};
  Word result;
  setup();
  if (cvm_hal_float(&hal, &vm)) return 0;
  CHECK(!hal.services[CVM_FLOAT_OP].call(&hal, args, &result));
  CHECK(result == 0x40600000u);
  args[0] = FP_CHANGE;
  args[3] = vm.memory_size - 7;
  CHECK(hal.services[CVM_FLOAT_OP].call(&hal, args, &result) < 0);
  args[0] = 255;
  CHECK(hal.services[CVM_FLOAT_OP].call(&hal, args, &result) < 0);
  return 0;
}

CASE(fixed_binding) {
  setup();
  CHECK(!cvm_hal_available(&hal, CVM_FIXED_OP, 0));
  cvm_hal_fixed(&hal, &vm);
  CHECK(cvm_hal_available(&hal, CVM_FIXED_OP, 0));
  CHECK(hal.services[CVM_FIXED_OP].arity == 7);
  cvm_hal_fixed(&hal, NULL);
  CHECK(!cvm_hal_available(&hal, CVM_FIXED_OP, 0));
  return 0;
}

CASE(fixed_validation) {
  Word args[] = {CVM_FX_DIV, 1, 0, 0, 16, FX_SATURATE, 61};
  Word out = 123;
  setup();
  cvm_hal_fixed(&hal, &vm);
  CHECK(hal.services[CVM_FIXED_OP].call(&hal, args, &out) < 0);
  args[6] = 0;
  CHECK(hal.services[CVM_FIXED_OP].call(&hal, args, &out) < 0);
  args[6] = 60;
  args[0] = 99;
  CHECK(hal.services[CVM_FIXED_OP].call(&hal, args, &out) < 0);
  args[0] = CVM_FX_DIV;
  args[5] = FX_WRAP + 1;
  CHECK(hal.services[CVM_FIXED_OP].call(&hal, args, &out) < 0);
  CHECK(memory[60] == 0xa5 && memory[61] == 0xa5 && out == 123);
  args[5] = FX_SATURATE;
  CHECK(!hal.services[CVM_FIXED_OP].call(&hal, args, &out));
  CHECK(out == 0x7fffffffu && memory[60] == (0xa5 | FX_DIVZERO));
  CHECK(memory[61] == 0xa5 && memory[63] == 0xa5);
  return 0;
}

CASE(fixed_math_binding) {
  setup();
  CHECK(!cvm_hal_available(&hal, CVM_FIXED_MATH_OP, 0));
  cvm_hal_fixed(&hal, &vm);
  CHECK(cvm_hal_available(&hal, CVM_FIXED_MATH_OP, 0));
  CHECK(hal.services[CVM_FIXED_MATH_OP].arity == 8);
  cvm_hal_fixed(&hal, NULL);
  CHECK(!cvm_hal_available(&hal, CVM_FIXED_MATH_OP, 0));
  return 0;
}

CASE(fixed_math_validation) {
  Word args[] = {CVM_FX_LOG, 0, 0, 16, 0, 0, FX_WRAP, 61};
  Word out = 42;
  CvmNative *fn;
  setup();
  cvm_hal_fixed(&hal, &vm);
  fn = &hal.services[CVM_FIXED_MATH_OP];
  CHECK(fn->call(&hal, args, &out) < 0);
  args[7] = 0;
  CHECK(fn->call(&hal, args, &out) < 0);
  args[7] = 60;
  args[6] = FX_WRAP + 1;
  CHECK(fn->call(&hal, args, &out) < 0);
  args[6] = FX_CHECKED;
  args[0] = 99;
  CHECK(fn->call(&hal, args, &out) < 0);
  CHECK(out == 42 && memory[60] == 0xa5);
  memory[60] = FX_DIVZERO;
  args[0] = CVM_FX_LOG;
  args[3] = 0xffffffffu;
  CHECK(!fn->call(&hal, args, &out) && !out);
  CHECK(memory[60] == (FX_INVALID | FX_DIVZERO));
  args[3] = 16;
  CHECK(!fn->call(&hal, args, &out) && !out);
  CHECK(memory[60] == (FX_INVALID | FX_DIVZERO | FX_DOMAIN));
  CHECK(memory[59] == 0xa5 && memory[61] == 0xa5);
  return 0;
}
