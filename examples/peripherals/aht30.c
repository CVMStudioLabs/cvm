/** @file Five live AHT30 samples on a Pico 2 with a 128x64 SSD1306. */
#ifndef CVM_OLED_ADDRESS
#define CVM_OLED_ADDRESS 0x3d
#endif
#include <displays/graphics.h>
#include <hal/timer.h>
#include <sensors/aht30.h>
#include <stdio.h>

/** Format tenths without an FPU, including readings between -1 and 0 C. */
static void format_value(char *text, int value, const char *unit) {
  int magnitude = value < 0 ? -value : value;
  snprintf(text, 24, "%s%d.%d %s", value < 0 ? "-" : "",
           magnitude / 10, magnitude % 10, unit);
}

/** Show the same validated sample on the display and USB console. */
static int display(int t, int rh) {
  char text[24];
  int errors = gfx_clear();
  errors += gfx_text(4, 2, "AHT30  LIVE", 1, GFX_ON);
  errors += gfx_line(3, 12, 124, 12, GFX_ON);
  format_value(text, t, "C");
  puts(text);
  errors += gfx_text(4, 18, text, 2, GFX_ON);
  format_value(text, rh, "% RH");
  puts(text);
  errors += gfx_text(4, 41, text, 2, GFX_ON);
  return errors ? CVM_I2C_RANGE : gfx_show();
}

/** Leave the last frame visible after the RAM program returns. */
int main(void) {
  int i, t, rh, status;
  delay_ms(100);
  status = gfx_begin(CVM_OLED_ADDRESS);
  for (i = 0; i < 5 && !status; ++i) {
    if (i)
      delay_ms(2000);
    status = aht30_sample(&t, &rh);
    if (status) {
      if (status == AHT30_CRC_ERROR)
        puts("AHT30: bad checksum");
      else if (status == CVM_I2C_REJECTED)
        puts("AHT30: check monitor support for 0x38");
      else if (status == CVM_I2C_TIMEOUT)
        puts("AHT30: measurement timeout");
      else
        puts("AHT30: check 0x38, power, SDA and SCL");
      return status;
    }
    status = display(t, rh);
  }
  if (status)
    puts(gfx_error(status));
  return status;
}
