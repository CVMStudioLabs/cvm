/** @file Show synthetic climate readings. No sensor is sampled. */
#include <displays/graphics.h>
#include <hal/timer.h>
#include <stdio.h>

/** Draw seven frames and leave the final picture visible. */
int main(void) {
  int frame, status, errors;
  int temperature, humidity;
  char value[16];
  status = gfx_begin(CVM_OLED_ADDRESS);
  for (frame = 0; frame < 7 && !status; ++frame) {
    errors = gfx_clear();
    temperature = 20 + frame;
    humidity = 60 - frame * 2;
    errors += gfx_text(4, 2, "SIMULATED DATA", 1, GFX_ON);
    errors += gfx_line(3, 12, 124, 12, GFX_ON);
    snprintf(value, sizeof value, "%d C", temperature);
    errors += gfx_text(4, 18, value, 2, GFX_ON);
    snprintf(value, sizeof value, "%d %% RH", humidity);
    errors += gfx_text(4, 41, value, 2, GFX_ON);
    status = errors ? CVM_I2C_RANGE : gfx_show();
    if (!status)
      delay_ms(250);
  }
  if (status)
    puts(gfx_error(status));
  return status;
}
