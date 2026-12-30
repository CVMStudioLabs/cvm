/** @file SSD1306 VM regression for fill. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_fill_rect(124, 60, 10, 10, 1))
    return 2;
  if (gfx_pixel(126, 61, 0))
    return 3;
  if (gfx_show())
    return 4;
  return 0;
}
