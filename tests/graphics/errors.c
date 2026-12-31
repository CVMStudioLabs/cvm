/** @file Describe every graphics status without an attached display. */
#include <displays/graphics.h>
#include <stdio.h>

/** Include one unrecognized result after the defined range. */
int main(void) {
  int i;
  for (i = 0; i <= 6; i++)
    puts(gfx_error(i));
  return 0;
}
