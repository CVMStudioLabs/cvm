#include "internal.h"
#ifndef CVM_FIXED_HAL
#include "transcendental_impl.h"

fixed_t fx_exp(fixed_t x) { return fx_exp_q(x, FIXED_FRAC_BITS); }
fixed_t fx_log(fixed_t x) { return fx_log_q(x, FIXED_FRAC_BITS); }
fixed_t fx_log10(fixed_t x) { return fx_log10_q(x, FIXED_FRAC_BITS); }
fixed_t fx_pow(fixed_t x, fixed_t y) { return fx_pow_q(x, y, FIXED_FRAC_BITS); }
#endif
