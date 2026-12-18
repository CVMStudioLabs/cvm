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
