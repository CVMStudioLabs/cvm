#include "internal.h"

double tanh(double x) {
  double result;
  int status = __cvm_native(CVM_MATH_OP, CVM_M_TANH, &x, 0, &result, 0);
  if (status)
    errno = status;
  return result;
}

float tanhf(float x) { return (float)tanh(x); }
