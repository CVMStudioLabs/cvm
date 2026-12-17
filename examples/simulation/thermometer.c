/* One-second samples. Each glyph is five columns of vertical pixels. */
#ifndef CVM_OLED_ADDRESS
#define CVM_OLED_ADDRESS 0x3d
#endif

#include <displays/ssd1306.h>
#include <hal/timer.h>
#include <sensors/tmp102.h>
#include <stdio.h>

static unsigned char font[][5] = {
    {62, 81, 73, 69, 62}, {0, 66, 127, 64, 0},   {66, 97, 81, 73, 70},
    {33, 65, 69, 75, 49}, {24, 20, 18, 127, 16}, {39, 69, 69, 69, 57},
    {60, 74, 73, 73, 48}, {1, 113, 9, 5, 3},     {54, 73, 73, 73, 54},
    {6, 73, 73, 41, 30},  {8, 8, 8, 8, 8},       {62, 65, 65, 65, 34},
    {0, 0, 96, 96, 0}};
static unsigned char line[66];
static int cursor;

static void glyph(int index) {
  int i;
  for (i = 0; i < 5; i++)
    line[cursor + i] = font[index][i];
  cursor += 6;
}
static void number(int n) {
  if (n >= 10)
    number(n / 10);
  glyph(n % 10);
  putchar('0' + n % 10);
}

/* Each sixteenth is exactly 625 ten-thousandths. No floating point. */
static void show_temperature(int value) {
  int fraction, divisor;
  if (value < 0) {
    glyph(10);
    putchar('-');
    value = -value;
  }
  number(value / 16);
  fraction = value % 16 * 625;
  if (fraction) {
    glyph(12);
    putchar('.');
    for (divisor = 1000; fraction; divisor /= 10) {
      number(fraction / divisor);
      fraction %= divisor;
    }
  }
  puts(" C");
}

int main(void) {
  int sample, value, status, i;
  if (oled_begin(CVM_OLED_ADDRESS))
    return 1;
  for (sample = 0; sample < 5; sample++) {
    cursor = 0;
    for (i = 0; i < sizeof line; i++)
      line[i] = 0;
    status = tmp102_sample(&value);
    if (status) {
      puts("sensor unavailable");
      glyph(10);
      glyph(10);
    } else {
      show_temperature(value);
    }
    cursor += 6;
    glyph(11);
    if (oled_page(3, 31, line, sizeof line))
      return 2;
    if (sample < 4)
      delay_ms(1000);
  }
  return 0;
}
