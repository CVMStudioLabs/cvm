/** @file SSD1306 VM regression for circle. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_circle(5, 4, 1, 1))
    return 2;
  if (gfx_circle(0, 0, 0, 1))
    return 3;
  if (gfx_show())
    return 4;
  return 0;
}
