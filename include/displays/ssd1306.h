#ifndef CVM_DISPLAY_SSD1306_H
#define CVM_DISPLAY_SSD1306_H

/* The legacy default matches a bare --ssd1306 simulator option. */
#ifndef CVM_OLED_ADDRESS
#define CVM_OLED_ADDRESS 0x3c
#endif

/** Initialize and clear a 128x64 charge-pump panel. Subsequent page
 * writes use the selected seven-bit address (0x3c or 0x3d). */
int oled_begin(unsigned int address);
/** Enable normal display mode on a page-addressed panel at 0x3c. */
int oled_enable(void);
/** Set the active panel's contrast (0..255). Zero is dim, not off. */
int oled_contrast(unsigned int level);
/** Write 1..128 columns of vertical pixel bytes within one page. */
int oled_page(unsigned int page, unsigned int column,
              const unsigned char *pixels, unsigned int count);
#endif
