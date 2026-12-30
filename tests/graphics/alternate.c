/** @file SSD1306 VM regression for alternate. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(60))
    return 1;
  if (gfx_pixel(4, 5, 1))
    return 2;
  if (gfx_show())
    return 3;
  return 0;
}
