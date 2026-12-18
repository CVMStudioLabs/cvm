#include "internal.h"

double modf(double x, double *whole) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_MODF, &x, 0, &result, whole);
  if (status)
    errno = status;
  return result;
}

float modff(float x, float *whole) {
  double integral;
  double fraction = modf(x, &integral);
  *whole = (float)integral;
  return (float)fraction;
}
