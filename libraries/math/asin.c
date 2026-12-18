#include "internal.h"

double asin(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_ASIN, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float asinf(float x) { return (float)asin(x); }
