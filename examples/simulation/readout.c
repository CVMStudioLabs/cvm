/** @file Format two example readings. No sensor is required or sampled. */
#ifndef CVM_OLED_ADDRESS
#define CVM_OLED_ADDRESS 0x3d
#endif
#include <displays/graphics.h>
#include <stdio.h>

/** Replace the two sample values with validated measurements when available. */
int main(void) {
  int temperature = 23, humidity = 52;
  char value[16];
  int errors = 0;
  int status = gfx_begin(CVM_OLED_ADDRESS);
  if (status) {
    puts("OLED initialization failed. Check the I2C address, SDA, SCL and power.");
    return status;
  }
  errors += gfx_text(3, 2, "SAMPLE DATA", 1, GFX_ON);
  errors += gfx_line(3, 12, 124, 12, GFX_ON);
  snprintf(value, sizeof value, "%d C", temperature);
  errors += gfx_text(3, 19, value, 2, GFX_ON);
  snprintf(value, sizeof value, "%d %% RH", humidity);
  errors += gfx_text(3, 41, value, 2, GFX_ON);
  if (errors) {
    puts("Invalid OLED drawing. Check dimensions, colors, scale (1-8) and bitmap data.");
    return CVM_I2C_RANGE;
  }
  status = gfx_show();
  if (status)
    puts("OLED write failed. Check the display connection.");
  return status;
}
