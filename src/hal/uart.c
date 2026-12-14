#include "hal.h"

static int receive(void *ctx) {
  const CvmUart *uart = ctx;
  unsigned char byte;
  if (uart->receive(uart->context, &byte))
    return -1;
  return byte;
}

static int transmit(int ch, void *ctx) {
  const CvmUart *uart = ctx;
  return uart->transmit(uart->context, (unsigned char)ch) ? -1 : ch;
}

void cvm_console_uart(Cvm *vm, CvmUart *uart) {
  vm->context = uart;
  vm->input = uart && uart->receive ? receive : NULL;
  vm->output = uart && uart->transmit ? transmit : NULL;
}

/* Native UART output is independent of the VM console route. */
static int write_byte(void *ctx, const Word *args, Word *result) {
  const CvmUart *uart = ((CvmHal *)ctx)->uart;
  *result = (unsigned char)args[0];
  return uart->transmit(uart->context, (unsigned char)*result);
}

void cvm_hal_uart(CvmHal *hal, const CvmUart *uart) {
  hal->uart = uart;
  hal->services[CVM_UART_WRITE].arity = 1;
  hal->services[CVM_UART_WRITE].call =
      uart && uart->transmit ? write_byte : NULL;
}
