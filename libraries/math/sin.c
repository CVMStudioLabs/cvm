#include "internal.h"

double sin(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_SIN, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float sinf(float x) { return (float)sin(x); }
