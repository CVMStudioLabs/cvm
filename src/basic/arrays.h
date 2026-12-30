/** @file Fixed-size arrays with checked row-major indexing. */
static void array_declaration(char *name) {
  int i, n = 0, size = 1, v, base;
  if (slot(name) >= 0)
    fail("duplicate declaration");
  bind_name(name, 0, 0);
  i = slot(name);
  do {
    spaces();
    if (n == 4 || !isdigit((unsigned char)*cursor))
      fail("expected up to four literal bounds");
    v = 0;
    while (isdigit((unsigned char)*cursor)) {
      v = v * 10 + *cursor++ - '0';
      if (v >= 32768)
        fail("array too large");
    }
    extent[i][n++] = ++v;
    if (size > 32768 / v)
      fail("array too large");
    size *= v;
  } while (take(','));
  need(')');
  if (word("as") && !word("integer"))
    fail("expected INTEGER");
  dimensions[i] = n;
  offsets[i] = reserve(size * 4);
  expose(i, 0);
  base = result(LOCAL, offsets[i], 0);
  emit(FILL, base, result(IMM, 0, 0), result(IMM, size * 4, 0), NULL, 0);
}
/* One failure block per function, emitted after the last return. */
static int bounds_failure;

/** Reuse the guest diagnostic. An empty range always fails the check. */
static void finish_bounds(void) {
  if (bounds_failure) {
    int args[2], trap;
    mark(bounds_failure);
    bounds_failure = 0;
    args[0] = args[1] = result(IMM, 0, 0);
    trap = call("cvm_b_index", 0, args, 2);
    emit(RET, trap, 0, 0, NULL, 0);
  }
}

/** Parse exactly one index per declared dimension. */
static int element(int i, int depth) {
  int j, args[2], index = result(IMM, 0, 0), checked;
  for (j = 0; j < dimensions[i]; j++) {
    if (j)
      need(',');
    args[0] = expression(0, depth + 1);
    if (types[args[0]] != INTEGER)
      fail("expected integer index");
    if (compact && level == 2) {
      /* Unsigned comparison also rejects negative subscripts. Check each
         dimension before evaluating the next, including on stores. */
      if (!bounds_failure)
        bounds_failure = label_id();
      branch(BGEUI, args[0], bounds_failure)->c = extent[i][j];
      if (!j)
        index = args[0];
      else
        index = result(ADD, result(MUL, index, result(IMM, extent[i][j], 0)),
                       args[0]);
      continue;
    }
    args[1] = result(IMM, extent[i][j], 0);
    checked = call("cvm_b_index", 0, args, 2);
    index = result(ADD, result(MUL, index, args[1]), checked);
  }
  need(')');
  return result(ADD, result(LOCAL, offsets[i], 0),
                result(MUL, index, result(IMM, 4, 0)));
}
