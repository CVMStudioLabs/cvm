#include "ssd1306.h"
#include <string.h>
static void clear_panel(void *ctx) {
  CvmSimOled *d = ctx;
  memset(d->ram, 0, sizeof d->ram);
  d->page = d->column = 0;
  d->inverse = d->enabled = 0;
}
static int panel_byte(void *ctx, unsigned char control, unsigned char byte) {
  CvmSimOled *d = ctx;
  if (control == 0x40) {
    d->ram[d->page][d->column] = byte;
    d->column = (d->column + 1) % 128;
  } else if (control != 0)
    return -1;
  else if (byte <= 15)
    d->column = (d->column & 112) | byte;
  else if (byte <= 0x17)
    d->column = (d->column & 15) | ((byte & 7) << 4);
  else if (byte >= 0xb0 && byte <= 0xb7)
    d->page = byte - 0xb0;
  else if (byte == 0xae || byte == 0xaf)
    d->enabled = byte & 1;
  else if (byte == 0xa6 || byte == 0xa7)
    d->inverse = byte & 1;
  else
    return -1;
  return 0;
}
static unsigned stream(void *ctx, int sending, Word address, Word reg,
                       unsigned char *data, Word n, Word *done) {
  (void)address;
  if (!sending)
    return CVM_I2C_REJECTED;
  for (*done = 0; *done < n; ++*done)
    if (panel_byte(ctx, (unsigned char)reg, data[*done]))
      return CVM_I2C_REJECTED;
  return CVM_I2C_OK;
}
int cvm_sim_oled_attach(CvmSimBus *bus, CvmSimOled *d) {
  if (!d)
    return -1;
  d->device.name = "SSD1306";
  d->device.context = d;
  d->device.read = NULL;
  d->device.write = panel_byte;
  d->device.reset = clear_panel;
  if (cvm_sim_attach(bus, 0x3c, &d->device))
    return -1;
  bus->options[0x3c].transfer = stream;
  clear_panel(d);
  return 0;
}
int cvm_sim_pixel(const CvmSimOled *d, unsigned x, unsigned y) {
  if (!d || !d->enabled || x >= 128 || y >= 64)
    return 0;
  return ((d->ram[y / 8][x] >> (y % 8)) & 1) ^ d->inverse;
}
