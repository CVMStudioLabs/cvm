/** @file SSD1306 VM regression for clear. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_line(0, 0, 127, 63, 1))
    return 2;
  if (gfx_show())
    return 3;
  if (gfx_clear())
    return 4;
  if (gfx_show())
    return 5;
  return 0;
}
