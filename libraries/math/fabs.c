#include "internal.h"

double fabs(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_FABS, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float fabsf(float x) { return (float)fabs(x); }
