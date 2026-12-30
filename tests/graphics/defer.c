/** @file SSD1306 VM regression for defer. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_pixel(12, 3, 1))
    return 2;
  return 0;
}
