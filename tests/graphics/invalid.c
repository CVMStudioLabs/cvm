/** @file Reject malformed operations without partially changing the canvas. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_line(0, 0, 1025, 0, 1) != CVM_I2C_RANGE)
    return 2;
  if (gfx_pixel(2, 2, 2) != CVM_I2C_RANGE)
    return 3;
  if (gfx_rect(1, 1, -1, 1, 1) != CVM_I2C_RANGE)
    return 4;
  if (gfx_circle(2, 2, 129, 1) != CVM_I2C_RANGE)
    return 5;
  if (gfx_font(2) != CVM_I2C_RANGE)
    return 6;
  if (gfx_text(0, 0, "A", 0, 1) != CVM_I2C_RANGE)
    return 7;
  if (gfx_bitmap(0, 0, 8, 2, "FF8", 1) != CVM_I2C_RANGE)
    return 8;
  if (gfx_bitmap(0, 0, 8, 2, "FF0Z", 1) != CVM_I2C_RANGE)
    return 9;
  if (gfx_bitmap(0, 0, 8, 2, "FFFF0", 1) != CVM_I2C_RANGE)
    return 10;
  return gfx_show();
}
