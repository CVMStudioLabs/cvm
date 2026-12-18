#include "internal.h"
#ifndef CVM_FIXED_HAL
#include "angles_impl.h"

fixed_t fx_sin(fixed_t angle) { return fx_sin_q(angle, FIXED_FRAC_BITS); }
fixed_t fx_cos(fixed_t angle) { return fx_cos_q(angle, FIXED_FRAC_BITS); }
fixed_t fx_tan(fixed_t angle) { return fx_tan_q(angle, FIXED_FRAC_BITS); }
fixed_t fx_atan(fixed_t x) { return fx_atan_q(x, FIXED_FRAC_BITS); }
fixed_t fx_atan2(fixed_t y, fixed_t x) {
  return fx_atan2_q(y, x, FIXED_FRAC_BITS);
}
#endif
