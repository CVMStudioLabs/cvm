#include "internal.h"

double atan(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_ATAN, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float atanf(float x) { return (float)atan(x); }
