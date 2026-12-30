/** @file SSD1306 VM regression for text. */
#include <displays/graphics.h>
int main(void) {
  if (gfx_begin(61))
    return 1;
  if (gfx_text(0, 6, "!", 2, 1))
    return 2;
  if (gfx_show())
    return 3;
  return 0;
}
