/** @file Optional BASIC math functions. */
#ifndef CVM_NO_FLOAT
#include <math.h>
/** Evaluate a real unary function in the existing math library. */
double *cvm_b_math(double *out, double *x, int op) {
  if (op == 0)
    *out = sqrt(*x);
  else if (op == 1)
    *out = sin(*x);
  else if (op == 2)
    *out = cos(*x);
  else if (op == 3)
    *out = log(*x);
  else
    *out = exp(*x);
  return out;
}
#else
typedef int basic_math_disabled;
#endif
