#ifndef CVM_DISPLAY_SSD1306_H
#define CVM_DISPLAY_SSD1306_H
/** Enable normal display mode on a page-addressed panel at 0x3c. */
int oled_enable(void);
/** Write 1..128 columns of vertical pixel bytes within one page. */
int oled_page(unsigned int page, unsigned int column,
              const unsigned char *pixels, unsigned int count);
#endif
