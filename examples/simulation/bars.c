/** @file Move a repeating series of sample levels across the display. */
#include <displays/graphics.h>
#include <hal/timer.h>
#include <stdio.h>

/** Draw seven frames and leave the final picture visible. */
int main(void) {
  int frame, status, errors;
  int bar, height;
  status = gfx_begin(CVM_OLED_ADDRESS);
  for (frame = 0; frame < 7 && !status; ++frame) {
    errors = gfx_clear();
    errors += gfx_text(4, 2, "LEVELS", 1, GFX_ON);
    errors += gfx_line(2, 61, 125, 61, GFX_ON);
    for (bar = 0; bar <= 9; ++bar) {
      height = 6 + ((bar + frame) * 13 % 40);
      errors += gfx_fill_rect(8 + bar * 12, 61 - height, 3, height, GFX_ON);
    }
    status = errors ? CVM_I2C_RANGE : gfx_show();
    if (!status)
      delay_ms(250);
  }
  if (status)
    puts(gfx_error(status));
  return status;
}
