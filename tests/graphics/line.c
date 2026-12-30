/** @file SSD1306 VM regression for line. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_line(3, 4, 3, -1, 1))
    return 2;
  if (gfx_line(8, 8, 0, 0, 1))
    return 3;
  if (gfx_show())
    return 4;
  return 0;
}
