/* One-second samples. Each glyph is five columns of vertical pixels. */
#ifndef CVM_OLED_ADDRESS
#define CVM_OLED_ADDRESS 0x3d
#endif

#include <displays/ssd1306.h>
#include <hal/timer.h>
#include <sensors/tmp102.h>
#include <stdio.h>
#include <fixed.h>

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
/* TMP102 counts are signed Q28.4. Convert once and use exactly the same
   rounded text for the console and the display. */
static void show_temperature(int value) {
  fixed_t celsius = fx_rescale(value, 4, 16);
  char text[16];
  int i, length = fx_to_string(celsius, text, sizeof text, 4);

  /* Remove the trailing fractional zeros and an empty decimal point. */
  while (length > 0 && text[length - 1] == '0')
    length--;
  if (length > 0 && text[length - 1] == '.')
    length--;

  for (i = 0; i < length; i++) {
    if (text[i] == '-')
      glyph(10);
    else if (text[i] == '.')
      glyph(12);
    else
      glyph(text[i] - '0');
    putchar(text[i]);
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
