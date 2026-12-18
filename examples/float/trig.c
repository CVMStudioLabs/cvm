#include <math.h>
int main(void) {
  double pi = 4 * atan(1);
  if (fabs(sin(pi / 6) - .5) > 1e-14)
    return 1;
  if (fabs(cos(pi) + 1) > 1e-14 || fabs(tan(pi / 4) - 1) > 1e-14)
    return 2;
  if (fabs(atan2(1, -1) - .75 * pi) > 1e-14)
    return 3;
  return fabs(acos(0) + asin(1) - pi) > 1e-14;
}
