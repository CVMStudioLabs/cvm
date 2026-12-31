/** @file Sweep a needle along a semicircle using integer offsets. */
#include <displays/graphics.h>
#include <hal/timer.h>
#include <stdio.h>

/** Draw seven frames and leave the final picture visible. */
int main(void) {
  int frame, status, errors;
  int tick;
  int dx[7];
  int dy[7];
  dx[0] = -54;
  dy[0] = 0;
  dx[1] = -47;
  dy[1] = 27;
  dx[2] = -27;
  dy[2] = 47;
  dx[3] = 0;
  dy[3] = 54;
  dx[4] = 27;
  dy[4] = 47;
  dx[5] = 47;
  dy[5] = 27;
  dx[6] = 54;
  dy[6] = 0;
  status = gfx_begin(CVM_OLED_ADDRESS);
  for (frame = 0; frame < 7 && !status; ++frame) {
    errors = gfx_clear();
    for (tick = 0; tick <= 6; ++tick) {
      errors += gfx_fill_circle(64 + dx[tick], 58 - dy[tick], 2, GFX_ON);
    }
    errors += gfx_line(64, 58, 64 + dx[frame], 58 - dy[frame], GFX_ON);
    errors += gfx_fill_circle(64, 58, 3, GFX_ON);
    errors += gfx_text(2, 47, "0", 1, GFX_ON);
    errors += gfx_text(110, 47, "60", 1, GFX_ON);
    status = errors ? CVM_I2C_RANGE : gfx_show();
    if (!status)
      delay_ms(250);
  }
  if (status)
    puts(gfx_error(status));
  return status;
}
