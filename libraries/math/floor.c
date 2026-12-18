#include "internal.h"

double floor(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_FLOOR, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float floorf(float x) { return (float)floor(x); }
