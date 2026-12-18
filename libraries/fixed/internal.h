#ifndef CVM_FIXED_INTERNAL_H
#define CVM_FIXED_INTERNAL_H
#include <fixed.h>
#include <limits.h>
void fx_fault(int bits);

typedef struct {
  unsigned hi, lo;
} FxWide;

void fx_product(FxWide *out, unsigned a, unsigned b);
void fx_shift(FxWide *out, unsigned a, int bits);
unsigned fx_quotient(FxWide *value, unsigned divisor);
void fx_increment(FxWide *value);
void fx_reduce(FxWide *value, int bits);
unsigned fx_magnitude(int x);
int fx_check(int bits);
int fx_finish(unsigned low, unsigned high, int negative);
int fx_zero_divisor(int sign);
unsigned fx_root(FxWide *value);
#endif
