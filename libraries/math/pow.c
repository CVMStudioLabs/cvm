#include "internal.h"

double pow(double x, double y) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_POW, &x, &y, &result, 0);
  if (status)
    errno = status;
  return result;
}

float powf(float x, float y) { return (float)pow(x, y); }
