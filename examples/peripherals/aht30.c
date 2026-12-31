/** @file Live AHT30 samples on a Pico 2 with a 128x64 SSD1306. */
#ifndef CVM_OLED_ADDRESS
#define CVM_OLED_ADDRESS 0x3d
#endif
#ifndef AHT30_SAMPLES
#define AHT30_SAMPLES 0
#endif
#include <displays/graphics.h>
#include <displays/ssd1306.h>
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
static int display(int t, int rh, int sample, const char *mode) {
  char text[24];
  int errors = gfx_clear();
#ifdef AHT30_STATUS
  snprintf(text, 24, "CVM Studio %s %d", mode, sample);
  errors += gfx_text(4, 2, text, 1, GFX_ON);
#else
  errors += gfx_text(34, 2, "CVM Studio", 1, GFX_ON);
#endif
  errors += gfx_line(3, 12, 124, 12, GFX_ON);
#ifdef AHT30_FAHRENHEIT
  /* Round to the nearest tenth on either side of zero. */
  t = 320 + (t * 9 + (t < 0 ? -2 : 2)) / 5;
  format_value(text, t, "F");
#else
  format_value(text, t, "C");
#endif
  puts(text);
  errors += gfx_text(4, 18, text, 2, GFX_ON);
  format_value(text, rh, "% RH");
  puts(text);
  errors += gfx_text(4, 41, text, 2, GFX_ON);
  return errors ? CVM_I2C_RANGE : gfx_show();
}

/** Sample until stopped, or finish after a requested number of readings. */
int main(void) {
  int t, rh, status, sample = 0;
  int eco = 0;
  int remaining = AHT30_SAMPLES;
  delay_ms(100);
  status = gfx_begin(CVM_OLED_ADDRESS);
  while (!status) {
    if (sample)
      delay_ms(eco ? 10000 : 2000);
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
    sample = sample % 9999 + 1;
#ifdef AHT30_ECO
    /* Show five bright startup readings before dimming. */
    if (!eco && sample == 6) {
      status = oled_contrast(16);
      if (status)
        break;
      eco = 1;
    }
#endif
    status = display(t, rh, sample,
                     remaining == 1 ? "DONE" : (eco ? "ECO" : "LIVE"));
    if (remaining > 0 && --remaining == 0)
      break;
  }
  if (status)
    puts(gfx_error(status));
  return status;
}
