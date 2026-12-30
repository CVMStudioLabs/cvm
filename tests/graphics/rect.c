/** @file SSD1306 VM regression for rect. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_rect(-1, 3, 4, 4, 1))
    return 2;
  if (gfx_line(0, 3, 2, 3, 0))
    return 3;
  if (gfx_rect(127, 63, 1, 1, 1))
    return 4;
  if (gfx_show())
    return 5;
  return 0;
}
