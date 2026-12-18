#include "internal.h"

double cos(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_COS, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float cosf(float x) { return (float)cos(x); }
