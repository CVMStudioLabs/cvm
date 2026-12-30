/** @file Exercise guest page transfers with an injected write failure. */
#include <displays/graphics.h>
#include <displays/ssd1306.h>

static int calls;
static unsigned int pages[4];

/** Model a blank SSD1306 at the factory address. */
int oled_begin(unsigned int address) {
  return address == 61 ? 0 : CVM_I2C_ABSENT;
}

/** Fail once on page two. Check the offset and content of every write. */
int oled_page(unsigned int page, unsigned int column,
              const unsigned char *pixels, unsigned int count) {
  if (calls >= 4 || column || count != 128 || pixels[12] != 1)
    return CVM_I2C_RANGE;
  pages[calls++] = page;
  if (calls == 2)
    return CVM_I2C_TIMEOUT;
  return 0;
}

/** A clean show does no work. Retrying resumes with the failed page. */
int main(void) {
  if (gfx_show() != CVM_I2C_UNAVAILABLE || gfx_begin(61) || gfx_show() || calls)
    return 1;
  gfx_pixel(12, 0, 1);
  gfx_pixel(12, 16, 1);
  gfx_pixel(12, 56, 1);
  if (calls || gfx_show() != CVM_I2C_TIMEOUT || calls != 2)
    return 2;
  if (gfx_show() || calls != 4 || pages[0] || pages[1] != 2 || pages[2] != 2 ||
      pages[3] != 7)
    return 3;
  gfx_pixel(12, 0, 1);
  if (gfx_show() || calls != 4)
    return 4;
  if (gfx_begin(60) != CVM_I2C_ABSENT || gfx_clear() != CVM_I2C_UNAVAILABLE)
    return 5;
  return 0;
}
