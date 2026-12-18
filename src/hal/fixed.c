/** @file
 * @brief Fixed-point native service using 32-bit integer arithmetic.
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

typedef struct {
  Word mode;
  unsigned char *flags;
} FxState;

/* Validate before writing any guest storage. Only the low byte contains
   sticky flags. All other bits and the policy stay in the guest. */
static int state_init(FxState *state, const Cvm *vm, Word mode, Word status) {
  if (mode > FX_WRAP || !status || status >= vm->memory_size ||
      vm->memory_size - status < 4)
    return -1;
  state->mode = mode;
  state->flags = vm->memory + status;
  return 0;
}

static Word finish(FxState *state, FxWide n, Word negative) {
  if (n.hi || n.lo > (negative ? 0x80000000u : 0x7fffffffu)) {
    *state->flags |= FX_OVERFLOW;
    if (state->mode == FX_CHECKED)
      return 0;
    if (state->mode == FX_SATURATE)
      return negative ? 0x80000000u : 0x7fffffffu;
  }
  return negative ? 0u - n.lo : n.lo;
}

static Word zero_divisor(FxState *state, Word a) {
  *state->flags |= FX_DIVZERO;
  if (!a || state->mode != FX_SATURATE)
    return 0;
  return NEG(a) ? 0x80000000u : 0x7fffffffu;
}

static Word arithmetic(FxState *state, Word op, Word a, Word b, Word t,
                       Word q) {
  Word negative = NEG(a), divisor, remainder, descending;
  FxWide n, base;
  if (q > 31 || (op == CVM_FX_RESCALE && b > 31)) {
    *state->flags |= FX_INVALID;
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
    if (!b)
      return zero_divisor(state, a);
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
  return finish(state, n, negative);
}

static int fixed_call(void *ctx, const Word *args, Word *out) {
  FxState state;
  const Cvm *vm = ((CvmHal *)ctx)->fixed_vm;
  if (args[0] > CVM_FX_RESCALE || state_init(&state, vm, args[5], args[6]))
    return -1;
  *out = arithmetic(&state, args[0], args[1], args[2], args[3], args[4]);
  return 0;
}

#include "fixed_math.h"

void cvm_hal_fixed(CvmHal *hal, const Cvm *vm) {
  hal->fixed_vm = vm;
  hal->services[CVM_FIXED_MATH_OP].arity = 8;
  hal->services[CVM_FIXED_MATH_OP].call = vm ? fixed_math_call : NULL;
  hal->services[CVM_FIXED_OP].arity = 7;
  hal->services[CVM_FIXED_OP].call = vm ? fixed_call : NULL;
}
