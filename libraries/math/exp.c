#include "internal.h"

double exp(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_EXP, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float expf(float x) { return (float)exp(x); }
