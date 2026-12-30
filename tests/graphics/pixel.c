/** @file SSD1306 VM regression for pixel. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_pixel(0, 0, 1))
    return 2;
  if (gfx_pixel(127, 63, 1))
    return 3;
  if (gfx_pixel(11, 8, 1))
    return 4;
  if (gfx_pixel(128, 64, 1))
    return 5;
  if (gfx_pixel(-1, 1, 1))
    return 6;
  if (gfx_show())
    return 7;
  return 0;
}
