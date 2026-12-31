/** @file Guest-side graphics. Only begin and show perform bus transfers. */
#include "fonts.h"
#include <displays/graphics.h>
#include <displays/ssd1306.h>

/* The session linker can import functions from this archive member in
   different cells. Named data symbols keep them on one canvas across cells. */
unsigned char cvm_gfx_canvas[1024];
int cvm_gfx_dirty, cvm_gfx_ready, cvm_gfx_small;

/** Bound geometry work and arithmetic even for off-screen input. */
static int valid(int x, int y, int color) {
  return x >= -1024 && x <= 1024 && y >= -1024 && y <= 1024 &&
         (color == 0 || color == 1);
}

/** Clip before indexing the SSD1306 page layout. */
static void plot(int x, int y, int color) {
  int index, bit, value;
  if (x < 0 || x >= 128 || y < 0 || y >= 64)
    return;
  index = (y >> 3) * 128 + x;
  bit = 1 << (y & 7);
  value = cvm_gfx_canvas[index];
  if (color)
    value |= bit;
  else
    value &= ~bit;
  if (cvm_gfx_canvas[index] != value) {
    cvm_gfx_canvas[index] = value;
    cvm_gfx_dirty |= 1 << (y >> 3);
  }
}

/** Reset the local image after panel initialization clears display RAM. */
int gfx_begin(unsigned int address) {
  int status;
  cvm_gfx_ready = 0;
  status = oled_begin(address);
  if (status)
    return status;
  cvm_gfx_ready = 1;
  cvm_gfx_small = 0;
  gfx_clear();
  cvm_gfx_dirty = 0;
  return 0;
}

/** Mark only pages containing lit pixels for erasure. */
int gfx_clear(void) {
  int i;
  if (!cvm_gfx_ready)
    return CVM_I2C_UNAVAILABLE;
  for (i = 0; i < 1024; i++) {
    if (cvm_gfx_canvas[i]) {
      cvm_gfx_canvas[i] = 0;
      cvm_gfx_dirty |= 1 << (i >> 7);
    }
  }
  return 0;
}

/** Leave a failed page and all subsequent dirty pages pending. */
int gfx_show(void) {
  int page, status;
  if (!cvm_gfx_ready)
    return CVM_I2C_UNAVAILABLE;
  for (page = 0; page < 8; page++) {
    if (cvm_gfx_dirty & (1 << page)) {
      status = oled_page(page, 0, cvm_gfx_canvas + page * 128, 128);
      if (status)
        return status;
      cvm_gfx_dirty &= ~(1 << page);
    }
  }
  return 0;
}

/** Change one visible dot. */
int gfx_pixel(int x, int y, int color) {
  if (!cvm_gfx_ready)
    return CVM_I2C_UNAVAILABLE;
  if (!valid(x, y, color))
    return CVM_I2C_RANGE;
  plot(x, y, color);
  return 0;
}

/** Bresenham's integer algorithm, including vertical and reversed lines. */
int gfx_line(int x, int y, int x2, int y2, int color) {
  int dx, dy, sx, sy, error, twice;
  if (!cvm_gfx_ready)
    return CVM_I2C_UNAVAILABLE;
  if (!valid(x, y, color) || !valid(x2, y2, color))
    return CVM_I2C_RANGE;
  sx = x < x2 ? 1 : -1;
  sy = y < y2 ? 1 : -1;
  dx = (x2 - x) * sx;
  dy = (y - y2) * sy;
  error = dx + dy;
  for (;;) {
    plot(x, y, color);
    if (x == x2 && y == y2)
      return 0;
    twice = error * 2;
    if (twice >= dy) {
      error += dy;
      x += sx;
    }
    if (twice <= dx) {
      error += dx;
      y += sy;
    }
  }
}

/** Draw a clipped horizontal span, including both ends. */
static void span(int x, int end, int y, int color) {
  if (y < 0 || y >= 64)
    return;
  if (x < 0)
    x = 0;
  if (end > 127)
    end = 127;
  while (x <= end) {
    plot(x, y, color);
    x++;
  }
}

/** Clip the iteration range without adding a border at the clipping edge. */
static int rectangle(int x, int y, int w, int h, int color, int fill) {
  int row;
  if (!cvm_gfx_ready)
    return CVM_I2C_UNAVAILABLE;
  if (!valid(x, y, color) || w < 1 || h < 1 || w > 1024 || h > 1024)
    return CVM_I2C_RANGE;
  for (row = y < 0 ? 0 : y; row < y + h && row < 64; row++) {
    if (fill || row == y || row == y + h - 1)
      span(x, x + w - 1, row, color);
    else {
      plot(x, row, color);
      plot(x + w - 1, row, color);
    }
  }
  return 0;
}

/** Draw only the perimeter. */
int gfx_rect(int x, int y, int w, int h, int color) {
  return rectangle(x, y, w, h, color, 0);
}

/** Draw all rows. */
int gfx_fill_rect(int x, int y, int w, int h, int color) {
  return rectangle(x, y, w, h, color, 1);
}

/** Draw the ends or the full width of a circle at one scan line. */
static void chord(int x, int y, int half, int color, int fill) {
  if (fill)
    span(x - half, x + half, y, color);
  else {
    plot(x - half, y, color);
    plot(x + half, y, color);
  }
}

/** Reflect a midpoint octant across the two axes and the diagonal. */
static int circle(int x, int y, int radius, int color, int fill) {
  int a, b, error;
  if (!cvm_gfx_ready)
    return CVM_I2C_UNAVAILABLE;
  if (!valid(x, y, color) || radius < 0 || radius > 128)
    return CVM_I2C_RANGE;
  a = radius;
  b = 0;
  error = 1 - radius;
  while (a >= b) {
    chord(x, y + b, a, color, fill);
    chord(x, y - b, a, color, fill);
    chord(x, y + a, b, color, fill);
    chord(x, y - a, b, color, fill);
    b++;
    if (error >= 0) {
      a--;
      error -= 2 * a;
    }
    error += 2 * b + 1;
  }
  return 0;
}

/** Draw a circle outline. */
int gfx_circle(int x, int y, int radius, int color) {
  return circle(x, y, radius, color, 0);
}

/** Draw a solid disk. */
int gfx_fill_circle(int x, int y, int radius, int color) {
  return circle(x, y, radius, color, 1);
}

/** Select the font for subsequent text calls. */
int gfx_font(int font) {
  if (!cvm_gfx_ready)
    return CVM_I2C_UNAVAILABLE;
  if (font != GFX_REGULAR && font != GFX_SMALL)
    return CVM_I2C_RANGE;
  cvm_gfx_small = font;
  return 0;
}

/** Render transparent glyphs, keeping line breaks relative to the origin. */
int gfx_text(int x, int y, const char *text, int scale, int color) {
  int start, c, w, h, i, j, k, bits;
  if (!cvm_gfx_ready)
    return CVM_I2C_UNAVAILABLE;
  if (!text || !valid(x, y, color) || scale < 1 || scale > 8)
    return CVM_I2C_RANGE;
  start = x;
  w = cvm_gfx_small ? 3 : 5;
  h = cvm_gfx_small ? 5 : 7;
  while (*text && y < 64) {
    c = *text++;
    if (c == 10) {
      x = start;
      y += (h + 1) * scale;
    } else if (x < 128) {
      for (i = 0; i < w; i++) {
        bits = glyph_column(c, i, cvm_gfx_small);
        for (j = 0; j < h; j++)
          if (bits & (1 << j))
            for (k = 0; k < scale; k++)
              span(x + i * scale, x + (i + 1) * scale - 1, y + j * scale + k,
                   color);
      }
      x += (w + 1) * scale;
    }
  }
  return 0;
}

/** Return a nibble, or -1 for invalid input. */
static int nibble(int c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

/** Validate the complete string before plotting any bits. */
int gfx_bitmap(int x, int y, int w, int h, const char *hex, int color) {
  int stride, i, j, value;
  if (!cvm_gfx_ready)
    return CVM_I2C_UNAVAILABLE;
  if (!hex || !valid(x, y, color) || w < 1 || w > 128 || h < 1 || h > 64)
    return CVM_I2C_RANGE;
  stride = ((w + 7) / 8) * 2;
  for (i = 0; i < stride * h; i++)
    if (nibble(hex[i]) < 0)
      return CVM_I2C_RANGE;
  if (hex[stride * h])
    return CVM_I2C_RANGE;
  for (j = 0; j < h; j++)
    for (i = 0; i < w; i++) {
      value = nibble(hex[j * stride + i / 4]);
      if (value & (8 >> (i & 3)))
        plot(x + i, y + j, color);
    }
  return 0;
}

/** Explain a single status without writing to the console or the bus. */
const char *gfx_error(int status) {
  switch (status) {
  case CVM_I2C_OK:
    return "OK";
  case CVM_I2C_UNAVAILABLE:
    return "OLED unavailable. Check I2C support and call gfx_begin first.";
  case CVM_I2C_ABSENT:
    return "OLED not responding. Check the I2C address, SDA, SCL and power.";
  case CVM_I2C_REJECTED:
    return "OLED request rejected. Check the controller and permitted addresses.";
  case CVM_I2C_TIMEOUT:
    return "OLED timeout. Check the bus wiring and pull-ups.";
  case CVM_I2C_RANGE:
    return "Invalid OLED drawing or argument. Check address, dimensions, colors, scale (1-8) and bitmap data.";
  }
  return "Unknown OLED status";
}
