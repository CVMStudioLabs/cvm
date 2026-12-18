#include <math.h>
int main(void) {
  double x = 1.25;
  return fabs(sinh(x) / cosh(x) - tanh(x)) > 1e-14 || coshf(0) != 1;
}
