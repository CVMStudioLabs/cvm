#include "internal.h"

double sqrt(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_SQRT, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float sqrtf(float x) { return (float)sqrt(x); }
