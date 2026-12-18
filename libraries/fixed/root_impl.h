/* Build the integer square root from the most significant bit down.
   The remainder exceeds the rounding midpoint exactly when it exceeds root. */
FX_SCOPE FxWord fx_root(FxWide *value) {
  FxWord bit, root = 0, remainder;
  FxWide square;
  for (bit = 0x80000000u; bit; bit >>= 1) {
    FxWord trial = root | bit;
    fx_product(&square, trial, trial);
    if (square.hi < value->hi ||
        (square.hi == value->hi && square.lo <= value->lo))
      root = trial;
  }
  fx_product(&square, root, root);
  remainder = value->lo - square.lo;
  if (value->hi - square.hi > (value->lo < square.lo) || remainder > root)
    root++;
  return root;
}

FX_SCOPE fixed_t fx_sqrt_q(FX_CONTEXT fixed_t x, FxInt bits) {
  FxWide n;
  if (!fx_check(FX_PASS bits))
    return 0;
  if (x < 0) {
    fx_fault(FX_PASS FX_DOMAIN);
    return 0;
  }
  fx_shift(&n, x, bits);
  return fx_finish(FX_PASS fx_root(&n), 0, 0);
}
