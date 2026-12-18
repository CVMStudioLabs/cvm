#include "internal.h"

double cosh(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_COSH, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float coshf(float x) { return (float)cosh(x); }
