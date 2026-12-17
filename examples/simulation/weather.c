/* One-second samples. Each glyph is five columns of vertical pixels. */
#include <displays/ssd1306.h>
#include <hal/timer.h>
#include <sensors/emc2101.h>
#include <stdio.h>

static unsigned char font[][5] = {
    {62, 81, 73, 69, 62}, {0, 66, 127, 64, 0},   {66, 97, 81, 73, 70},
    {33, 65, 69, 75, 49}, {24, 20, 18, 127, 16}, {39, 69, 69, 69, 57},
    {60, 74, 73, 73, 48}, {1, 113, 9, 5, 3},     {54, 73, 73, 73, 54},
    {6, 73, 73, 41, 30},  {8, 8, 8, 8, 8},       {62, 65, 65, 65, 34}};
static unsigned char line[36];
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
int main(void) {
  int sample, degrees, status, i;
  if (oled_begin(CVM_OLED_ADDRESS))
    return 1;
  for (sample = 0; sample < 5; sample++) {
    cursor = 0;
    for (i = 0; i < 36; i++)
      line[i] = 0;
    status = emc2101_sample(&degrees);
    if (status) {
      puts("sensor unavailable");
      glyph(10);
      glyph(10);
    } else {
      if (degrees < 0) {
        glyph(10);
        putchar('-');
        degrees = -degrees;
      }
      number(degrees);
      puts(" C");
    }
    cursor += 6;
    glyph(11);
    if (oled_page(3, 44, line, 36))
      return 2;
    if (sample < 4)
      delay_ms(1000);
  }
  return 0;
}
