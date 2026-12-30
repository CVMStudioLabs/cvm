/** @file SSD1306 VM regression for bitmap. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_bitmap(0, 7, 9, 2, "80ff4100", 1))
    return 2;
  if (gfx_show())
    return 3;
  return 0;
}
