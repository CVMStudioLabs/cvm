/** @file Check SSD1306 orientation and full screen addressing without a sensor. */
#ifndef CVM_OLED_ADDRESS
#define CVM_OLED_ADDRESS 0x3d
#endif
#include <displays/ssd1306.h>
#include <stdio.h>

/** Draw a bright frame, a rising diagonal and a square in the upper left. */
int main(void) {
  unsigned char pixels[128];
  int page, column, y;
  if (oled_begin(CVM_OLED_ADDRESS)) {
    puts("OLED initialization failed");
    return 1;
  }
  for (page = 0; page < 8; ++page) {
    for (column = 0; column < 128; ++column) {
      y = 63 - column / 2;
      pixels[column] = page == 0 ? 1 : (page == 7 ? 128 : 0);
      if (page == y / 8)
        pixels[column] |= 1 << (y % 8);
      if (column == 0 || column == 127 ||
          (page == 1 && column >= 8 && column < 16))
        pixels[column] = 255;
    }
    if (oled_page(page, 0, pixels, sizeof pixels)) {
      puts("OLED page write failed");
      return 2;
    }
  }
  puts("OLED pattern sent");
  return 0;
}
