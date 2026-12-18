#include <float.h>
int main(void) {
  if (1.f + FLT_EPSILON == 1 || 1. + DBL_EPSILON == 1)
    return 1;
  if (FLT_MIN <= 0 || FLT_MAX >= DBL_MAX)
    return 2;
  return LDBL_MIN != DBL_MIN || FLT_RADIX != 2;
}
