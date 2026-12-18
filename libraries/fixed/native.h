fixed_t fx_add(fixed_t a, fixed_t b) {
  return __cvm_native(CVM_FIXED_OP, CVM_FX_ADD, a, b, 0, 0, policy, &errors);
}

fixed_t fx_sub(fixed_t a, fixed_t b) {
  return __cvm_native(CVM_FIXED_OP, CVM_FX_SUB, a, b, 0, 0, policy, &errors);
}

fixed_t fx_mul(fixed_t a, fixed_t b) {
  return __cvm_native(CVM_FIXED_OP, CVM_FX_MUL, a, b, 0, FIXED_FRAC_BITS,
                      policy, &errors);
}

fixed_t fx_mul_q(fixed_t a, fixed_t b, int bits) {
  return __cvm_native(CVM_FIXED_OP, CVM_FX_MUL, a, b, 0, bits, policy, &errors);
}

fixed_t fx_div(fixed_t a, fixed_t b) {
  return __cvm_native(CVM_FIXED_OP, CVM_FX_DIV, a, b, 0, FIXED_FRAC_BITS,
                      policy, &errors);
}

fixed_t fx_div_q(fixed_t a, fixed_t b, int bits) {
  return __cvm_native(CVM_FIXED_OP, CVM_FX_DIV, a, b, 0, bits, policy, &errors);
}

fixed_t fx_lerp(fixed_t a, fixed_t b, fixed_t t) {
  return __cvm_native(CVM_FIXED_OP, CVM_FX_LERP, a, b, t, FIXED_FRAC_BITS,
                      policy, &errors);
}

fixed_t fx_lerp_q(fixed_t a, fixed_t b, fixed_t t, int bits) {
  return __cvm_native(CVM_FIXED_OP, CVM_FX_LERP, a, b, t, bits, policy,
                      &errors);
}

fixed_t fx_rescale(fixed_t a, int b, int to) {
  return __cvm_native(CVM_FIXED_OP, CVM_FX_RESCALE, a, b, 0, to, policy,
                      &errors);
}

/* Service 24 carries five operands so range mapping can pass both intervals. */
fixed_t fx_sin(fixed_t x) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_SIN, x, 0, FIXED_FRAC_BITS, 0,
                      0, policy, &errors);
}

fixed_t fx_sin_q(fixed_t x, int bits) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_SIN, x, 0, bits, 0, 0, policy,
                      &errors);
}

fixed_t fx_cos(fixed_t x) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_COS, x, 0, FIXED_FRAC_BITS, 0,
                      0, policy, &errors);
}

fixed_t fx_cos_q(fixed_t x, int bits) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_COS, x, 0, bits, 0, 0, policy,
                      &errors);
}

fixed_t fx_tan(fixed_t x) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_TAN, x, 0, FIXED_FRAC_BITS, 0,
                      0, policy, &errors);
}

fixed_t fx_tan_q(fixed_t x, int bits) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_TAN, x, 0, bits, 0, 0, policy,
                      &errors);
}

fixed_t fx_atan(fixed_t x) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_ATAN, x, 0, FIXED_FRAC_BITS, 0,
                      0, policy, &errors);
}

fixed_t fx_atan_q(fixed_t x, int bits) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_ATAN, x, 0, bits, 0, 0, policy,
                      &errors);
}

fixed_t fx_atan2(fixed_t y, fixed_t x) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_ATAN2, y, x, FIXED_FRAC_BITS, 0,
                      0, policy, &errors);
}

fixed_t fx_atan2_q(fixed_t y, fixed_t x, int bits) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_ATAN2, y, x, bits, 0, 0, policy,
                      &errors);
}

fixed_t fx_exp(fixed_t x) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_EXP, x, 0, FIXED_FRAC_BITS, 0,
                      0, policy, &errors);
}

fixed_t fx_exp_q(fixed_t x, int bits) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_EXP, x, 0, bits, 0, 0, policy,
                      &errors);
}

fixed_t fx_log(fixed_t x) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_LOG, x, 0, FIXED_FRAC_BITS, 0,
                      0, policy, &errors);
}

fixed_t fx_log_q(fixed_t x, int bits) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_LOG, x, 0, bits, 0, 0, policy,
                      &errors);
}

fixed_t fx_log10(fixed_t x) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_LOG10, x, 0, FIXED_FRAC_BITS, 0,
                      0, policy, &errors);
}

fixed_t fx_log10_q(fixed_t x, int bits) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_LOG10, x, 0, bits, 0, 0, policy,
                      &errors);
}

fixed_t fx_pow(fixed_t x, fixed_t y) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_POW, x, y, FIXED_FRAC_BITS, 0,
                      0, policy, &errors);
}

fixed_t fx_pow_q(fixed_t x, fixed_t y, int bits) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_POW, x, y, bits, 0, 0, policy,
                      &errors);
}

fixed_t fx_sqrt(fixed_t x) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_SQRT, x, 0, FIXED_FRAC_BITS, 0,
                      0, policy, &errors);
}

fixed_t fx_sqrt_q(fixed_t x, int bits) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_SQRT, x, 0, bits, 0, 0, policy,
                      &errors);
}

fixed_t fx_hypot(fixed_t x, fixed_t y) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_HYPOT, x, y, 0, 0, 0, policy,
                      &errors);
}

fixed_t fx_map(fixed_t x, fixed_t a, fixed_t b, fixed_t low, fixed_t high) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_MAP, x, a, b, low, high, policy,
                      &errors);
}

fixed_t fx_min(fixed_t a, fixed_t b) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_MIN, a, b, 0, 0, 0, policy,
                      &errors);
}

fixed_t fx_max(fixed_t a, fixed_t b) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_MAX, a, b, 0, 0, 0, policy,
                      &errors);
}

fixed_t fx_clamp(fixed_t x, fixed_t low, fixed_t high) {
  return __cvm_native(CVM_FIXED_MATH_OP, CVM_FX_CLAMP, x, low, high, 0, 0,
                      policy, &errors);
}
