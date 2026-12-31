/** @file Buffered, monochrome drawing for a 128 by 64 SSD1306. */
#ifndef CVM_GRAPHICS_H
#define CVM_GRAPHICS_H
#include <cvm_devices.h>
#ifndef CVM_OLED_ADDRESS
#define CVM_OLED_ADDRESS 0x3c
#endif
#define GFX_OFF 0
#define GFX_ON 1
#define GFX_REGULAR 0
#define GFX_SMALL 1

/** Describe an I2C or drawing result. The returned text is read-only. */
const char *gfx_error(int status);
/** Initialize the panel and start a blank canvas with the regular font. */
int gfx_begin(unsigned int address);
/** Clear the canvas without changing the font. */
int gfx_clear(void);
/** Transfer changed pages. Retry after an error to finish the frame. */
int gfx_show(void);
/** Set or erase one pixel. Coordinates are measured from the top left. */
int gfx_pixel(int x, int y, int color);
/** Draw a segment including both endpoints. */
int gfx_line(int x, int y, int x2, int y2, int color);
/** Outline a rectangle with the given pixel dimensions. */
int gfx_rect(int x, int y, int width, int height, int color);
/** Fill a rectangle, clipping at the display edges. */
int gfx_fill_rect(int x, int y, int width, int height, int color);
/** Outline a circle centered on (x,y). */
int gfx_circle(int x, int y, int radius, int color);
/** Fill a circle centered on (x,y). */
int gfx_fill_circle(int x, int y, int radius, int color);
/** Select GFX_REGULAR (5x7) or GFX_SMALL (3x5). */
int gfx_font(int font);
/** Draw transparent text at integer magnification 1 through 8. */
int gfx_text(int x, int y, const char *text, int scale, int color);
/** Draw one-bit hex rows, leftmost pixel first, padded to whole bytes. */
int gfx_bitmap(int x, int y, int width, int height, const char *hex, int color);
#endif
