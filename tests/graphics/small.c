/** @file SSD1306 VM regression for small. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_font(GFX_SMALL))
    return 2;
  if (gfx_text(0, 0, "a", 1, 1))
    return 3;
  if (gfx_show())
    return 4;
  return 0;
}
