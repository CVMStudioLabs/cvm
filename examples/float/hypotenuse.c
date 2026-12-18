#include <math.h>
#include <stdio.h>
int main(void) {
  float x = 3.0f;
  double y = 4.0;
  double length = sqrt(x * x + y * y);
  printf("Length = %.2f\n", length);
  return length != 5;
}
