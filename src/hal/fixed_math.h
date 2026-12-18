/** @file
 * @brief Native adapters for the shared fixed-point math algorithms.
 *
 * The VM has a signed 32-bit scalar. Match the unsigned Word selection
 * in cvm.h and avoid out-of-range unsigned-to-signed conversions.
 */
#if UINT_MAX == 4294967295UL
typedef int FxInt;
#else
typedef long FxInt;
#endif
typedef FxInt fixed_t;

static FxInt signed_word(Word x) { return NEG(x) ? -1 - (FxInt)~x : (FxInt)x; }

static void fx_fault(FxState *state, int flags) {
  *state->flags |= (unsigned char)flags;
}

static int fx_check(FxState *state, FxInt bits) {
  if (bits >= 0 && bits <= 31)
    return 1;
  fx_fault(state, FX_INVALID);
  return 0;
}

static Word fx_magnitude(FxInt x) { return magnitude((Word)x); }

static FxInt fx_finish(FxState *state, Word low, Word high, int negative) {
  FxWide n;
  n.lo = low;
  n.hi = high;
  return signed_word(finish(state, n, negative));
}

static FxInt fx_zero_divisor(FxState *state, FxInt sign) {
  return signed_word(zero_divisor(state, (Word)sign));
}

static FxInt fx_rescale(FxState *state, FxInt x, int from, int to) {
  return signed_word(arithmetic(state, CVM_FX_RESCALE, (Word)x, from, 0, to));
}

static FxInt fx_from_int_q(FxState *state, FxInt x, int bits) {
  return fx_rescale(state, x, 0, bits);
}

static FxInt fx_mul_q(FxState *state, FxInt x, FxInt y, int bits) {
  return signed_word(arithmetic(state, CVM_FX_MUL, (Word)x, (Word)y, 0, bits));
}

static FxInt fx_div_q(FxState *state, FxInt x, FxInt y, int bits) {
  return signed_word(arithmetic(state, CVM_FX_DIV, (Word)x, (Word)y, 0, bits));
}

/* In the portable archive both markers expand to nothing. Native calls
   explicitly thread the current guest's policy and flags through helpers. */
#define FX_CONTEXT FxState *state,
#define FX_PASS state,
#include "../../libraries/fixed/angles_impl.h"
#include "../../libraries/fixed/root_impl.h"
#include "../../libraries/fixed/transcendental_impl.h"
#include "../../libraries/fixed/utility_impl.h"
#undef FX_CONTEXT
#undef FX_PASS

static int fixed_math_call(void *ctx, const Word *args, Word *out) {
  const Cvm *vm = ((CvmHal *)ctx)->fixed_vm;
  FxState state;
  FxInt a = signed_word(args[1]), b = signed_word(args[2]);
  FxInt q = signed_word(args[3]), result;
  if (state_init(&state, vm, args[6], args[7]))
    return -1;
  switch (args[0]) {
  case CVM_FX_SIN:
    result = fx_sin_q(&state, a, q);
    break;
  case CVM_FX_COS:
    result = fx_cos_q(&state, a, q);
    break;
  case CVM_FX_TAN:
    result = fx_tan_q(&state, a, q);
    break;
  case CVM_FX_ATAN:
    result = fx_atan_q(&state, a, q);
    break;
  case CVM_FX_ATAN2:
    result = fx_atan2_q(&state, a, b, q);
    break;
  case CVM_FX_EXP:
    result = fx_exp_q(&state, a, q);
    break;
  case CVM_FX_LOG:
    result = fx_log_q(&state, a, q);
    break;
  case CVM_FX_LOG10:
    result = fx_log10_q(&state, a, q);
    break;
  case CVM_FX_POW:
    result = fx_pow_q(&state, a, b, q);
    break;
  case CVM_FX_SQRT:
    result = fx_sqrt_q(&state, a, q);
    break;
  case CVM_FX_HYPOT:
    result = fx_hypot(&state, a, b);
    break;
  case CVM_FX_MAP:
    result =
        fx_map(&state, a, b, q, signed_word(args[4]), signed_word(args[5]));
    break;
  case CVM_FX_MIN:
    result = fx_min(a, b);
    break;
  case CVM_FX_MAX:
    result = fx_max(a, b);
    break;
  case CVM_FX_CLAMP:
    result = fx_clamp(&state, a, b, q);
    break;
  default:
    return -1;
  }
  *out = (Word)result;
  return 0;
}
