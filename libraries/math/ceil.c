#include "internal.h"

double ceil(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_CEIL, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float ceilf(float x) { return (float)ceil(x); }
