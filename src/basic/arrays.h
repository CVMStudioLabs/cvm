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
/** Parse exactly one index per declared dimension. */
static int element(int i, int depth) {
  int j, args[2], index = result(IMM, 0, 0), checked;
  for (j = 0; j < dimensions[i]; j++) {
    if (j)
      need(',');
    args[0] = expression(0, depth + 1);
    if (types[args[0]] != INTEGER)
      fail("expected integer index");
    args[1] = result(IMM, extent[i][j], 0);
    checked = call("cvm_b_index", 0, args, 2);
    index = result(ADD, result(MUL, index, args[1]), checked);
  }
  need(')');
  return result(ADD, result(LOCAL, offsets[i], 0),
                result(MUL, index, result(IMM, 4, 0)));
}
