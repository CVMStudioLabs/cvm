#include "internal.h"
#ifndef CVM_FIXED_HAL
#include "root_impl.h"

fixed_t fx_sqrt(fixed_t x) { return fx_sqrt_q(x, FIXED_FRAC_BITS); }
#endif
