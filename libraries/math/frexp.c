#include "internal.h"

double frexp(double x, int *exp) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_FREXP, &x, 0, &result, exp);
  if (status)
    errno = status;
  return result;
}

float frexpf(float x, int *exp) { return (float)frexp(x, exp); }
