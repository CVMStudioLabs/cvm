#include "sim.h"
#include <stdlib.h>
#include <time.h>
#include <string.h>

/* Driver line numbers select bits in separate virtual input/output words.
   Only the BSP knows which physical pins those bits represent. */
static const CvmPin generic[] = {{CVM_LED_GREEN, CVM_GPIO_TOGGLE, 5, 0},
                                 {CVM_BUTTON_USER, CVM_GPIO_GET, 0, 0}};
static const CvmPin f446re[] = {{CVM_LED_GREEN, CVM_GPIO_TOGGLE, 5, 0},
                                {CVM_BUTTON_USER, CVM_GPIO_GET, 13, 1}};
static const CvmPin feather[] = {{CVM_LED_USER, CVM_GPIO_TOGGLE, 7, 0}};
static const CvmPin pico2[] = {{CVM_LED_GREEN, CVM_GPIO_TOGGLE, 25, 0},
                               {CVM_LED_GREEN, CVM_GPIO_GET, 25, 0}};
/* Test fixtures only. These bit positions are not package pin numbers. */
static const CvmPin esp32p4[] = {{CVM_LED_USER, CVM_GPIO_TOGGLE, 1, 0},
                                 {CVM_BUTTON_USER, CVM_GPIO_GET, 0, 0}};
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
static const SimProfile profiles[] = {
    {"sim", "OUT5", "IN0", "green", generic, COUNT(generic)},
    {"sim-f446re", "PA5", "PC13", "green", f446re, COUNT(f446re)},
    {"sim-esp32p4", "OUT1", "IN0", "green", esp32p4, COUNT(esp32p4)},
    {"sim-feather", "GP7", "none", "red", feather, COUNT(feather)},
    {"sim-pico2", "GP25", "none", "green", pico2, COUNT(pico2)}};

static void gpio_write(Sim *s, Word value) {
  s->output = value;
  s->writes++;
}
static int toggle_line(void *ctx, Word line, Word *level) {
  Sim *s = ctx;
  Word mask = (Word)1 << line;
  gpio_write(s, s->output ^ mask);
  *level = s->output & mask;
  return 0;
}
static int get_line(void *ctx, Word line, Word *level) {
  Sim *s = ctx;
  /* GP25 reads the output latch, independent of injected inputs. */
  Word bits = s->board.pins == pico2 && line == 25 ? s->output : s->input;
  *level = bits & ((Word)1 << line);
  return 0;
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
  if (s->capture && !sim_frame(s, s->capture))
    return -1;
  if (duration && s->before_delay && s->before_delay(s, duration))
    return -1;
  sim_advance(s, duration);
  *result = s->millis;
  return 0;
}
static int spi_transfer(void *ctx, unsigned char tx, unsigned char *rx) {
  (void)ctx;
  *rx = tx;
  return 0;
}
static int bank_write(void *ctx, unsigned char reg, unsigned char byte) {
  Sim *s = ctx;
  s->i2c[reg] = byte;
  return 0;
}
static int bank_read(void *ctx, unsigned char reg, unsigned char *byte) {
  Sim *s = ctx;
  *byte = s->i2c[reg];
  return 0;
}
static void bank_reset(void *ctx) {
  Sim *s = ctx;
  memset(s->i2c, 0, sizeof s->i2c);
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
  Word i;
  cvm_events_reset(&s->events);
  s->input = s->output = s->writes = s->millis = 0;
  for (i = 0; i < s->board.count; i++) {
    const CvmPin *pin = &s->board.pins[i];
    if (pin->active_low) {
      Word mask = (Word)1 << pin->line;
      if (pin->service == CVM_GPIO_GET)
        s->input |= mask;
      else
        s->output |= mask;
    }
  }
  cvm_sim_bus_reset(&s->bus);
  s->next_change = 0;
  sim_advance(s, 0);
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

#include "streams.h"

static int guest_exit(void *context, const Word *args, Word *result) {
  (void)context;
  *result = args[0];
  return CVM_NATIVE_HALT;
}

static int guest_time(void *context, const Word *args, Word *result) {
  (void)context;
  if (args[0]) {
    clock_t ticks = clock();
    double ms = (double)ticks * 1000.0 / CLOCKS_PER_SEC;
    *result = ticks == (clock_t)-1 || ms < 0 || ms >= 4294967295.0
                  ? (Word)-1 : (Word)ms;
  } else {
    *result = (Word)time(NULL);
  }
  return 0;
}

static void runtime_services(CvmHal *hal) {
  hal->services[CVM_FILE].arity = 4;
  hal->services[CVM_FILE].call = stream_call;
  hal->services[CVM_EXIT].arity = 1;
  hal->services[CVM_EXIT].call = guest_exit;
  hal->services[CVM_TIME].arity = 1;
  hal->services[CVM_TIME].call = guest_time;
}

const CvmHost *hosted_init(Sim *s, Cvm *vm, const HostOptions *options,
                           FILE *input) {
  static const CvmRegion gpio = {CVM_GPIO_INPUT, CVM_GPIO_OUTPUT + 3, read_gpio,
                                 write_gpio};
  CvmConsole terminal;
  Word i;
  s->allow_files = options->files && !options->profile;
  s->vm = vm;
  for (i = 0; i < CVM_STREAM_COUNT; i++)
    s->files[i] = NULL;
  terminal.context = input;
  terminal.input = input ? terminal_input : NULL;
  terminal.output = terminal_output;
  cvm_console_attach(vm, &terminal);
  if (!options->profile) {
    memset(&s->hal, 0, sizeof s->hal);
    s->hal.host.natives = s->hal.services;
    s->hal.host.native_count = CVM_FIXED_MATH_OP + 1;
    s->hal.host.context = &s->hal;
    runtime_services(&s->hal);
    cvm_hal_fixed(&s->hal, vm);
    cvm_hal_float(&s->hal, vm);
    return &s->hal.host;
  }

  s->profile = options->profile;
  s->board.context = s;
  s->board.pins = s->profile->pins;
  s->board.count = s->profile->count;
  s->board.toggle = toggle_line;
  s->board.get = get_line;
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
  cvm_sim_bus_init(&s->bus);
  s->bank.name = "register bank";
  s->bank.context = s;
  s->bank.read = bank_read;
  s->bank.write = bank_write;
  s->bank.reset = bank_reset;
  if (cvm_sim_attach(&s->bus, 0x50, &s->bank))
    return NULL;
  if (options->with_sensor &&
      (cvm_sim_emc2101_init(&s->sensor, options->celsius) ||
       cvm_sim_emc2101_attach(&s->bus, &s->sensor)))
    return NULL;

  if (options->with_tmp102 &&
      cvm_sim_tmp102_attach(&s->bus, &s->tmp102, options->tmp_celsius * 16))
    return NULL;
  s->capture = NULL;
  s->before_delay = NULL;
  s->live_snapshot = NULL;
  s->changes = 0;
  s->oled_address = options->oled_address ? options->oled_address : 0x3c;
  if (options->with_oled && cvm_sim_oled_attach_at(&s->bus, &s->display, s->oled_address))
    return NULL;
  if (options->trace && !sim_load_trace(s, options->trace))
    return NULL;
  cvm_hal_init(&s->hal);
  runtime_services(&s->hal);
  cvm_hal_fixed(&s->hal, vm);
  cvm_hal_float(&s->hal, vm);
  if (cvm_hal_board(&s->hal, &s->board))
    return NULL;
  for (i = 0; i < s->board.count; ++i)
    if (s->board.pins[i].line >= 32)
      return NULL;
  if (cvm_events_init(&s->events, s->records,
                      sizeof s->records / sizeof s->records[0], NULL) ||
      cvm_hal_events(&s->hal, vm, &s->events))
    return NULL;
  sim_reset(s);
  cvm_hal_gpio(&s->hal, &s->gpio);
  cvm_hal_uart(&s->hal, &s->uart);
  cvm_hal_timer(&s->hal, &s->timer);
  cvm_hal_spi(&s->hal, &s->spi);
  cvm_hal_i2c(&s->hal, &s->bus.driver);
  cvm_hal_transfers(&s->hal, vm, cvm_sim_transfer);
  s->hal.host.regions = &gpio;
  s->hal.host.region_count = 1;
  if (options->uart_console)
    cvm_console_uart(vm, &s->uart);
  return &s->hal.host;
}

int sim_parse_temperature(const char *text, int *out) {
  long n;
  char *end;
  if (!text)
    return 0;
  n = strtol(text, &end, 10);
  if (text == end || *end || n < -64 || n > 127)
    return 0;
  *out = (int)n;
  return 1;
}

/* Both runners accept --option value and --option=value. */
int host_option(char **argv, int *index, HostOptions *options) {
  const char *arg = argv[*index], *value;
  int target = !strcmp(arg, "--target") || !strncmp(arg, "--target=", 9);
  int sensor = !strcmp(arg, "--emc2101") || !strncmp(arg, "--emc2101=", 10);
  int tmp = !strcmp(arg, "--tmp102") || !strncmp(arg, "--tmp102=", 9);
  int trace = !strcmp(arg, "--replay") || !strncmp(arg, "--replay=", 9);
  if (!strcmp(arg, "--files")) {
    options->files = 1;
    return 1;
  }
  if (!strcmp(arg, "--ssd1306") || !strcmp(arg, "--ssd1306=0x3c") ||
      !strcmp(arg, "--ssd1306=0x3d")) {
    if (options->with_oled)
      return 0;
    options->oled_address = !strcmp(arg, "--ssd1306=0x3d") ? 0x3d : 0x3c;
    options->with_oled = 1;
    return 1;
  }
  if (!trace && !tmp && !sensor && !target && strcmp(arg, "--console") &&
      strncmp(arg, "--console=", 10))
    return 0;
  value = strchr(arg, '=');
  value = value ? value + 1 : argv[++*index];
  if (!value)
    return 0;
  if (trace) {
    if (options->trace || !*value)
      return 0;
    options->trace = value;
    return 1;
  }
  if (tmp) {
    if (options->with_tmp102 ||
        !sim_parse_temperature(value, &options->tmp_celsius) ||
        options->tmp_celsius < -40 || options->tmp_celsius > 125)
      return 0;
    options->with_tmp102 = 1;
    return 1;
  }
  if (sensor) {
    if (options->with_sensor ||
        !sim_parse_temperature(value, &options->celsius))
      return 0;
    options->with_sensor = 1;
    return 1;
  }
  if (target) {
    size_t i;
    options->profile = NULL;
    if (!strcmp(value, "vm"))
      return 1;
    for (i = 0; i < COUNT(profiles); i++)
      if (!strcmp(value, profiles[i].name)) {
        options->profile = &profiles[i];
        return 1;
      }
    return 0;
  } else {
    if (strcmp(value, "stdio") && strcmp(value, "uart"))
      return 0;
    options->uart_console = !strcmp(value, "uart");
  }
  return 1;
}

/** Write the same machine-readable board state at a pause or after Run. */
void sim_snapshot(Sim *s, FILE *out) {
  if (s->profile) {
    Word pin, address;
    unsigned x, y;
    for (address = 8; address <= 0x77; address++) {
      unsigned i;
      CvmSimControl c;
      for (i = 0; !cvm_sim_control(&s->bus, address, i, &c); i++)
        fprintf(out, "\036input 0x%02lx %s %d %d %d %s\n", (unsigned long)(address),
                c.name, c.value, c.minimum, c.maximum, c.unit);
    }
    for (pin = 0; pin < s->board.count; pin++) {
      const CvmPin *led = &s->board.pins[pin];
      if (led->device == CVM_LED_USER) {
        int high = (s->output & ((Word)1 << led->line)) != 0;
        fprintf(out, "\036led %s\n", high != led->active_low ? "on" : "off");
      }
    }
    fprintf(out, "\036gpio_input %lu\n", (unsigned long)s->input);
    fprintf(out, "\036board %lu %lu %lu\n", (unsigned long)(s->millis),
            (unsigned long)(s->events.count), (unsigned long)(s->output));
    if (cvm_sim_find(&s->bus, 0x4c))
      fprintf(out, "\036temperature %d\n", s->sensor.celsius);
    if (cvm_sim_find(&s->bus, s->oled_address)) {
      fputs("\036oled ", out);
      for (y = 0; y < 64; y++)
        for (x = 0; x < 128; x += 4) {
          unsigned i, bits = 0;
          for (i = 0; i < 4; i++)
            bits = bits * 2 + cvm_sim_pixel(&s->display, x + i, y);
          fputc("0123456789abcdef"[bits], out);
        }
      fputc('\n', out);
      if (!s->display.written)
        fputs("\036oled_idle 1\n", out);
    }
  }
}
