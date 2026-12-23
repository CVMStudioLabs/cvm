/** @file BASIC binary64 operations with caller-owned results. */
#ifndef CVM_NO_FLOAT
#include <stdio.h>
#include <stdlib.h>
/** Convert an integer or decimal string. */
double *cvm_b_real(double *out, int n, char *s) {
  if (s)
    *out = atof(s);
  else
    *out = n;
  return out;
}
/** Evaluate arithmetic without returning a pointer into the callee. */
double *cvm_b_arith(double *out, double *a, double *b, int op) {
  if (op == 0)
    *out = *a + *b;
  else if (op == 1)
    *out = *a - *b;
  else if (op == 2)
    *out = *a * *b;
  else
    *out = *a / *b;
  return out;
}
/** Return the result of the requested ordered comparison. */
int cvm_b_compare(double *a, double *b, int op) {
  if (op == 0)
    return *a == *b;
  if (op == 1)
    return *a != *b;
  if (op == 2)
    return *a < *b;
  return *a <= *b;
}
/** Convert a floating expression to a signed word. */
int cvm_b_int(double *a) { return (int)*a; }
/** Use the guest formatter for locale-independent output. */
int cvm_b_print(double *a) { return printf("%g", *a); }
#else
typedef int basic_real_disabled;
#endif
