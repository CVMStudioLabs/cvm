#include "internal.h"

double ldexp(double x, int exp) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_LDEXP, &x, 0, &result, exp);
  if (status)
    errno = status;
  return result;
}

float ldexpf(float x, int exp) { return (float)ldexp(x, exp); }
