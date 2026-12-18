#include "internal.h"

double log(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_LOG, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float logf(float x) { return (float)log(x); }
