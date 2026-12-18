#include "internal.h"

double acos(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_ACOS, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float acosf(float x) { return (float)acos(x); }
