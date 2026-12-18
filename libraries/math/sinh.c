#include "internal.h"

double sinh(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_SINH, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float sinhf(float x) { return (float)sinh(x); }
