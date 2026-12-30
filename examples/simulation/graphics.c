/** @file Draw a framed greeting with an icon and a small signal trace. */
#ifndef CVM_OLED_ADDRESS
#define CVM_OLED_ADDRESS 0x3d
#endif
#include <displays/graphics.h>

/** Compose the frame in RAM and transfer it in one call. */
int main(void) {
  int status = gfx_begin(CVM_OLED_ADDRESS);
  if (status)
    return status;
  gfx_rect(0, 0, 128, 64, GFX_ON);
  gfx_text(5, 6, "CVM STUDIO", 2, GFX_ON);
  gfx_line(5, 24, 122, 24, GFX_ON);
  gfx_circle(17, 43, 12, GFX_ON);
  gfx_fill_circle(17, 43, 3, GFX_ON);
  gfx_line(30, 44, 40, 44, GFX_ON);
  gfx_line(40, 44, 46, 32, GFX_ON);
  gfx_line(46, 32, 52, 54, GFX_ON);
  gfx_line(52, 54, 58, 44, GFX_ON);
  gfx_line(58, 44, 66, 44, GFX_ON);
  gfx_fill_rect(72, 32, 49, 13, GFX_ON);
  gfx_font(GFX_SMALL);
  gfx_text(74, 36, "PICO 2", 1, GFX_OFF);
  gfx_bitmap(110, 34, 8, 8, "0066FFFF7E3C1800", GFX_OFF);
  gfx_text(73, 50, "HELLO WORLD!", 1, GFX_ON);
  return gfx_show();
}
