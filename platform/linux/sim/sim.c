#include "sim.h"
#include <string.h>

static void gpio_write(Sim *s, Word value) {
  s->output = value;
  s->writes++;
}
static int gpio_set(void *ctx, Word mask, Word *result) {
  Sim *s = ctx;
  gpio_write(s, s->output | mask);
  *result = s->output;
  return 0;
}
static int gpio_clear(void *ctx, Word mask, Word *result) {
  Sim *s = ctx;
  gpio_write(s, s->output & ~mask);
  *result = s->output;
  return 0;
}
static int gpio_read(void *ctx, Word *result) {
  *result = ((Sim *)ctx)->input;
  return 0;
}
static int millis(void *ctx, Word *result) {
  *result = ((Sim *)ctx)->millis;
  return 0;
}
static int delay_ms(void *ctx, Word duration, Word *result) {
  Sim *s = ctx;
  s->millis += duration;
  *result = s->millis;
  return 0;
}
static int spi_transfer(void *ctx, unsigned char tx, unsigned char *rx) {
  (void)ctx;
  *rx = tx;
  return 0;
}
static int i2c_write(void *ctx, Word address, Word reg, unsigned char byte) {
  Sim *s = ctx;
  if (address != 0x50 || reg >= sizeof s->i2c)
    return -1;
  s->i2c[reg] = byte;
  return 0;
}
static int i2c_read(void *ctx, Word address, Word reg, unsigned char *byte) {
  Sim *s = ctx;
  if (address != 0x50 || reg >= sizeof s->i2c)
    return -1;
  *byte = s->i2c[reg];
  return 0;
}
static int read_gpio(void *ctx, Word addr, Word width, Word *value) {
  Sim *s = ((CvmHal *)ctx)->gpio->context;
  if (width != 4)
    return -1;
  *value = addr == CVM_GPIO_INPUT ? s->input : s->output;
  return 0;
}
static int write_gpio(void *ctx, Word addr, Word width, Word value) {
  if (width != 4 || addr != CVM_GPIO_OUTPUT)
    return -1;
  gpio_write(((CvmHal *)ctx)->gpio->context, value);
  return 0;
}

void sim_reset(Sim *s) {
  s->input = s->output = s->writes = s->millis = 0;
  memset(s->i2c, 0, sizeof s->i2c);
}

static int terminal_input(void *ctx) { return getc((FILE *)ctx); }
static int terminal_output(int ch, void *ctx) {
  (void)ctx;
  return putchar(ch);
}
static int uart_receive(void *ctx, unsigned char *byte) {
  int ch = terminal_input(ctx);
  if (ch == EOF)
    return -1;
  *byte = (unsigned char)ch;
  return 0;
}
static int uart_transmit(void *ctx, unsigned char byte) {
  return terminal_output(byte, ctx) == EOF;
}

const CvmHost *hosted_init(Sim *s, Cvm *vm, const HostOptions *options,
                           FILE *input) {
  static const CvmRegion gpio = {CVM_GPIO_INPUT, CVM_GPIO_OUTPUT + 3, read_gpio,
                                 write_gpio};
  CvmConsole terminal;
  terminal.context = input;
  terminal.input = input ? terminal_input : NULL;
  terminal.output = terminal_output;
  cvm_console_attach(vm, &terminal);
  if (!options->simulate)
    return NULL;

  sim_reset(s);
  s->gpio.context = s;
  s->gpio.set = gpio_set;
  s->gpio.clear = gpio_clear;
  s->gpio.read = gpio_read;
  s->uart.context = input;
  s->uart.receive = input ? uart_receive : NULL;
  s->uart.transmit = uart_transmit;
  s->timer.context = s;
  s->timer.millis = millis;
  s->timer.delay_ms = delay_ms;
  s->spi.context = s;
  s->spi.transfer = spi_transfer;
  s->bus.context = s;
  s->bus.read = i2c_read;
  s->bus.write = i2c_write;

  cvm_hal_init(&s->hal);
  cvm_hal_gpio(&s->hal, &s->gpio);
  cvm_hal_uart(&s->hal, &s->uart);
  cvm_hal_timer(&s->hal, &s->timer);
  cvm_hal_spi(&s->hal, &s->spi);
  cvm_hal_i2c(&s->hal, &s->bus);
  s->hal.host.regions = &gpio;
  s->hal.host.region_count = 1;
  if (options->uart_console)
    cvm_console_uart(vm, &s->uart);
  return &s->hal.host;
}

/* Both runners accept --option value and --option=value. */
int host_option(char **argv, int *index, HostOptions *options) {
  const char *arg = argv[*index], *value;
  int target = !strcmp(arg, "--target") || !strncmp(arg, "--target=", 9);
  if (!target && strcmp(arg, "--console") && strncmp(arg, "--console=", 10))
    return 0;
  value = strchr(arg, '=');
  value = value ? value + 1 : argv[++*index];
  if (!value)
    return 0;
  if (target) {
    if (strcmp(value, "sim") && strcmp(value, "vm"))
      return 0;
    options->simulate = !strcmp(value, "sim");
  } else {
    if (strcmp(value, "stdio") && strcmp(value, "uart"))
      return 0;
    options->uart_console = !strcmp(value, "uart");
  }
  return 1;
}
