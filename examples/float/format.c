#include <math.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  char text[64];
  if (snprintf(text, sizeof text, "%+08.2f %.3g %#.0Lf", sqrtf(2), .012345,
               2.0L) != 18)
    return 1;
  if (strcmp(text, "+0001.41 0.0123 2."))
    return 2;
  if (sprintf(text, "%.2E", 1250.) < 0 || strncmp(text, "1.25E+", 6))
    return 3;
  if (snprintf(text, 5, "%.3f", -0.0) != 6 || strcmp(text, "-0.0"))
    return 4;
  return snprintf(text, 5, "%.65f", 1.) >= 0;
}
