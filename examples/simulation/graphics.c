/** @file Draw a framed greeting with an icon and a small signal trace. */
#ifndef CVM_OLED_ADDRESS
#define CVM_OLED_ADDRESS 0x3d
#endif
#include <displays/graphics.h>
#include <stdio.h>

/** Compose the frame in RAM and transfer it in one call. */
int main(void) {
  int errors = 0;
  int status = gfx_begin(CVM_OLED_ADDRESS);
  if (status) {
    puts("OLED initialization failed. Check the I2C address, SDA, SCL and power.");
    return status;
  }
  errors += gfx_rect(0, 0, 128, 64, GFX_ON);
  errors += gfx_text(5, 6, "CVM STUDIO", 2, GFX_ON);
  errors += gfx_line(5, 24, 122, 24, GFX_ON);
  errors += gfx_circle(17, 43, 12, GFX_ON);
  errors += gfx_fill_circle(17, 43, 3, GFX_ON);
  errors += gfx_line(30, 44, 40, 44, GFX_ON);
  errors += gfx_line(40, 44, 46, 32, GFX_ON);
  errors += gfx_line(46, 32, 52, 54, GFX_ON);
  errors += gfx_line(52, 54, 58, 44, GFX_ON);
  errors += gfx_line(58, 44, 66, 44, GFX_ON);
  errors += gfx_fill_rect(72, 32, 49, 13, GFX_ON);
  errors += gfx_font(GFX_SMALL);
  errors += gfx_text(74, 36, "PICO 2", 1, GFX_OFF);
  errors += gfx_bitmap(110, 34, 8, 8, "0066FFFF7E3C1800", GFX_OFF);
  errors += gfx_text(73, 50, "HELLO WORLD!", 1, GFX_ON);
  if (errors) {
    puts("Invalid OLED drawing. Check dimensions, colors, scale (1-8) and bitmap data.");
    return CVM_I2C_RANGE;
  }
  status = gfx_show();
  if (status)
    puts("OLED write failed. Check the display connection.");
  return status;
}
