#include "internal.h"

double fmod(double x, double y) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_FMOD, &x, &y, &result, 0);
  if (status)
    errno = status;
  return result;
}

float fmodf(float x, float y) { return (float)fmod(x, y); }
