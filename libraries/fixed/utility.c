#include "internal.h"
#ifndef CVM_FIXED_HAL
#include "utility_impl.h"

fixed_t fx_lerp_q(fixed_t a, fixed_t b, fixed_t t, int bits) {
  if (!fx_check(bits))
    return 0;
  return interpolate(a, b, fx_magnitude(t), 1u << bits, t < 0);
}
fixed_t fx_lerp(fixed_t a, fixed_t b, fixed_t t) {
  return fx_lerp_q(a, b, t, FIXED_FRAC_BITS);
}
#endif
