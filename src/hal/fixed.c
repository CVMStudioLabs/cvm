/** @file
 * @brief Fixed-point native service using only unsigned 32-bit arithmetic.
 */
#include "../../include/cvm_fixed_ops.h"
#include "hal.h"

typedef Word FxWord;
typedef struct {
  Word hi, lo;
} FxWide;
#define FX_SCOPE static
#include "../../libraries/fixed/wide_impl.h"

#define NEG(x) ((x) >> 31)
static Word magnitude(Word x) { return NEG(x) ? 0u - x : x; }

/* Combine signed magnitudes without overflowing a signed intermediate.
   Return the sign of the sum, leaving its magnitude in x. */
static Word combine(FxWide *x, Word negative, FxWide y, Word minus) {
  Word low = x->lo;
  if (negative == minus) {
    x->lo += y.lo;
    x->hi += y.hi + (x->lo < low);
  } else if (x->hi > y.hi || (x->hi == y.hi && low >= y.lo)) {
    x->lo -= y.lo;
    x->hi -= y.hi + (low < y.lo);
  } else {
    x->lo = y.lo - low;
    x->hi = y.hi - x->hi - (y.lo < low);
    negative = minus;
  }
  return negative;
}

static int fixed_call(void *ctx, const Word *args, Word *out) {
  const Cvm *vm = ((CvmHal *)ctx)->fixed_vm;
  Word op = args[0], a = args[1], b = args[2], t = args[3], q = args[4];
  Word mode = args[5], status = args[6], negative = NEG(a);
  Word divisor, remainder, descending;
  FxWide n, base;
  unsigned char *flags;
  if (op > CVM_FX_RESCALE || mode > FX_WRAP || !status ||
      status >= vm->memory_size || vm->memory_size - status < 4)
    return -1;
  /* Only the low byte contains flags. Preserve every other bit. */
  flags = vm->memory + status;
  if (q > 31 || (op == CVM_FX_RESCALE && b > 31)) {
    *flags |= FX_INVALID;
    *out = 0;
    return 0;
  }
  switch (op) {
  case CVM_FX_ADD:
  case CVM_FX_SUB:
    n.hi = base.hi = 0;
    n.lo = magnitude(a);
    base.lo = magnitude(b);
    negative = combine(&n, negative, base, NEG(b) ^ (op == CVM_FX_SUB));
    break;
  case CVM_FX_MUL:
    negative ^= NEG(b);
    fx_product(&n, magnitude(a), magnitude(b));
    fx_reduce(&n, q);
    break;
  case CVM_FX_DIV:
    if (!b) {
      *flags |= FX_DIVZERO;
      *out =
          mode == FX_SATURATE && a ? (negative ? 0x80000000u : 0x7fffffffu) : 0;
      return 0;
    }
    negative ^= NEG(b);
    divisor = magnitude(b);
    fx_shift(&n, magnitude(a), (int)q);
    remainder = fx_quotient(&n, divisor);
    if (remainder >= divisor - remainder)
      fx_increment(&n);
    break;
  case CVM_FX_LERP:
    /* Round (a * 2^q + (b - a) * t) only once. The difference can
       span the entire unsigned range, including opposite endpoints. */
    descending = (b ^ 0x80000000u) < (a ^ 0x80000000u);
    fx_product(&n, descending ? a - b : b - a, magnitude(t));
    fx_shift(&base, magnitude(a), (int)q);
    negative = combine(&n, descending ^ NEG(t), base, NEG(a));
    fx_reduce(&n, q);
    break;
  default: /* CVM_FX_RESCALE */
    fx_shift(&n, magnitude(a), q > b ? (int)(q - b) : 0);
    if (q < b)
      fx_reduce(&n, (int)(b - q));
    break;
  }
  *out = negative ? 0u - n.lo : n.lo;
  if (n.hi || n.lo > (negative ? 0x80000000u : 0x7fffffffu)) {
    *flags |= FX_OVERFLOW;
    if (mode == FX_CHECKED)
      *out = 0;
    else if (mode == FX_SATURATE)
      *out = negative ? 0x80000000u : 0x7fffffffu;
  }
  return 0;
}

void cvm_hal_fixed(CvmHal *hal, const Cvm *vm) {
  hal->fixed_vm = vm;
  hal->services[CVM_FIXED_OP].arity = 7;
  hal->services[CVM_FIXED_OP].call = vm ? fixed_call : NULL;
}
