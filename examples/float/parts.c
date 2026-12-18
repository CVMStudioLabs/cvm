#include <math.h>
int main(void) {
  int exponent;
  double integral;
  float part;
  double mantissa = frexp(-12.0, &exponent);
  if (mantissa != -.75 || exponent != 4)
    return 1;
  if (ldexp(mantissa, exponent) != -12 || ldexp(1, -3) != .125)
    return 2;
  if (modf(-2.75, &integral) != -.75 || integral != -2)
    return 3;
  if (modff(1.5f, &part) != .5f || part != 1)
    return 4;
  return frexpf(.25f, &exponent) != .5f || exponent != -1;
}
