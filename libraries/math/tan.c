#include "internal.h"

double tan(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_TAN, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float tanf(float x) { return (float)tan(x); }
