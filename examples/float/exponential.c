#include <math.h>
int main(void) {
  if (fabs(exp(log(3.5)) - 3.5) > 1e-14)
    return 1;
  if (fabs(log10(1000) - 3) > 1e-14)
    return 2;
  return pow(2, -2) != .25 || sqrt(81) != 9 || sqrtf(.25f) != .5f;
}
