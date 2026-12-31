/** @file Initialize a blank OLED and add drawing commands before show. */
#include <displays/graphics.h>
#include <stdio.h>

/** Send a blank first frame. */
int main(void) {
  int errors = 0;
  int status = gfx_begin(CVM_OLED_ADDRESS);
  if (status) {
    puts(gfx_error(status));
    return status;
  }
  /* Add drawing calls here. For example, uncomment the next line. */
  /* errors += gfx_pixel(64, 32, GFX_ON); */
  if (errors) {
    puts(gfx_error(CVM_I2C_RANGE));
    return CVM_I2C_RANGE;
  }
  status = gfx_show();
  if (status)
    puts(gfx_error(status));
  return status;
}
