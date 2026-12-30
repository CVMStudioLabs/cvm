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
  int status = gfx_begin(CVM_OLED_ADDRESS);
  if (status)
    return status;
  gfx_text(3, 2, "SAMPLE DATA", 1, GFX_ON);
  gfx_line(3, 12, 124, 12, GFX_ON);
  snprintf(value, sizeof value, "%d C", temperature);
  gfx_text(3, 19, value, 2, GFX_ON);
  snprintf(value, sizeof value, "%d %% RH", humidity);
  gfx_text(3, 41, value, 2, GFX_ON);
  return gfx_show();
}
