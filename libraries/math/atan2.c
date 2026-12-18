#include "internal.h"

double atan2(double x, double y) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_ATAN2, &x, &y, &result, 0);
  if (status)
    errno = status;
  return result;
}

float atan2f(float x, float y) { return (float)atan2(x, y); }
