#include "internal.h"

double log10(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_LOG10, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float log10f(float x) { return (float)log10(x); }
