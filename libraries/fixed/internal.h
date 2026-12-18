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
/* The guest keeps policy in its own address space. The native build
   supplies a per-call context to the same integer algorithms. */
#define FX_SCOPE
#define FX_CONTEXT
#define FX_PASS
#define FxWord unsigned
#define FxInt int
#endif
