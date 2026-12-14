#include "sim.h"
#include <string.h>

static void gpio_write(Sim *s, Word value) {
  s->output = value;
  s->writes++;
}
static int gpio_set(void *ctx, const Word *args, Word *result) {
  Sim *s = ctx;
  gpio_write(s, s->output | args[0]);
  *result = s->output;
  return 0;
}
static int gpio_clear(void *ctx, const Word *args, Word *result) {
  Sim *s = ctx;
  gpio_write(s, s->output & ~args[0]);
  *result = s->output;
  return 0;
}
static int gpio_read(void *ctx, const Word *args, Word *result) {
  Sim *s = ctx;
  (void)args;
  *result = s->input;
  return 0;
}
static int uart_write(void *ctx, const Word *args, Word *result) {
  Cvm *vm = ((Sim *)ctx)->vm;
  *result = args[0] & 255;
  return !vm->output || vm->output((int)*result, vm->context) < 0;
}
static int millis(void *ctx, const Word *args, Word *result) {
  (void)args;
  *result = ((Sim *)ctx)->millis;
  return 0;
}
static int delay_ms(void *ctx, const Word *args, Word *result) {
  Sim *s = ctx;
  s->millis += args[0];
  *result = s->millis;
  return 0;
}
static int spi_transfer(void *ctx, const Word *args, Word *result) {
  (void)ctx;
  *result = args[0] & 255;
  return 0;
}
static int i2c_write(void *ctx, const Word *args, Word *result) {
  Sim *s = ctx;
  if (args[0] != 0x50 || args[1] >= sizeof s->i2c)
    return -1;
  s->i2c[args[1]] = (unsigned char)args[2];
  *result = s->i2c[args[1]];
  return 0;
}
static int i2c_read(void *ctx, const Word *args, Word *result) {
  Sim *s = ctx;
  if (args[0] != 0x50 || args[1] >= sizeof s->i2c)
    return -1;
  *result = s->i2c[args[1]];
  return 0;
}
static int read_gpio(void *ctx, Word addr, Word width, Word *value) {
  Sim *s = ctx;
  if (width != 4)
    return -1;
  *value = addr == CVM_GPIO_INPUT ? s->input : s->output;
  return 0;
}
static int write_gpio(void *ctx, Word addr, Word width, Word value) {
  if (width != 4 || addr != CVM_GPIO_OUTPUT)
    return -1;
  gpio_write(ctx, value);
  return 0;
}
void sim_init(Sim *s, Cvm *vm) {
  /* Order matches the native IDs in cvm_devices.h. */
  static const CvmNative functions[] = {
      {1, gpio_set},     {1, gpio_clear}, {0, gpio_read},
      {1, uart_write},   {0, millis},     {1, delay_ms},
      {1, spi_transfer}, {3, i2c_write},  {2, i2c_read}};
  static const CvmRegion gpio = {CVM_GPIO_INPUT, CVM_GPIO_OUTPUT + 3, read_gpio,
                                 write_gpio};
  s->input = s->output = s->writes = s->millis = 0;
  memset(s->i2c, 0, sizeof s->i2c);
  s->vm = vm;
  s->host.context = s;
  s->host.natives = functions;
  s->host.native_count = sizeof functions / sizeof functions[0];
  s->host.regions = &gpio;
  s->host.region_count = 1;
}

int target_option(char **argv, int *index, int *simulate) {
  const char *name = argv[*index];
  if (!strcmp(name, "--target")) {
    name = argv[++*index];
    if (!name)
      return -1;
  } else if (!strncmp(name, "--target=", 9))
    name += 9;
  else
    return 0;
  if (!strcmp(name, "sim"))
    *simulate = 1;
  else if (!strcmp(name, "vm"))
    *simulate = 0;
  else
    return -1;
  return 1;
}
