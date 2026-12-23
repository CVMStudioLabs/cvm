/** @file Select the existing guest fixed and floating services. */
static int real_value(int v, int text) {
  int args[3];
  args[0] = result(LOCAL, reserve(8), 0);
  args[1] = v;
  args[2] = text;
  return typed(call("cvm_b_real", 0, args, 3), REAL);
}
static int convert(int v, int t) {
  if (types[v] == t)
    return v;
  if (types[v] == STRING || t == STRING)
    fail("incompatible assignment");
  if (t == INTEGER)
    return call(types[v] == REAL ? "cvm_b_int" : "fx_to_int", 0, &v, 1);
  if (types[v] != INTEGER)
    fail("convert through INTEGER explicitly");
  if (t == FIXED)
    return typed(call("fx_from_int", 0, &v, 1), FIXED);
  return real_value(v, result(IMM, 0, 0));
}
static int numeric(int op, int a, int b) {
  int t = types[a] > types[b] ? types[a] : types[b], args[4], cmp;
  a = convert(a, t);
  b = convert(b, t);
  cmp = op == EQ ? 0 : op == NE ? 1 : op == SLT ? 2 : op == SLE ? 3 : -1;
  if (t == FIXED) {
    if (cmp >= 0)
      return result(op, a, b);
    args[0] = a;
    args[1] = b;
    return typed(call(op == ADD    ? "fx_add"
                      : op == SUB  ? "fx_sub"
                      : op == MUL  ? "fx_mul"
                      : op == SDIV ? "fx_div"
                                   : "fx_mod",
                      0, args, 2),
                 FIXED);
  }
  if (cmp >= 0) {
    args[0] = a;
    args[1] = b;
    args[2] = result(IMM, cmp, 0);
    return call("cvm_b_compare", 0, args, 3);
  }
  if (op == SREM)
    fail("MOD requires integer or fixed");
  args[0] = result(LOCAL, reserve(8), 0);
  args[1] = a;
  args[2] = b;
  args[3] = result(IMM, op == ADD ? 0 : op == SUB ? 1 : op == MUL ? 2 : 3, 0);
  return typed(call("cvm_b_arith", 0, args, 4), REAL);
}
/** Compare contents rather than temporary addresses in SELECT CASE. */
static int equal_value(int a, int b) {
  int args[2];
  if (types[a] == STRING || types[b] == STRING) {
    if (types[a] != types[b])
      fail("mixed CASE types");
    args[0] = a;
    args[1] = b;
    return result(EQ, call("strcmp", 0, args, 2), result(IMM, 0, 0));
  }
  if (types[a] || types[b])
    return numeric(EQ, a, b);
  return result(EQ, a, b);
}
/** Convert numeric conditions to VM words before testing zero. */
static int condition(int v) {
  if (types[v] == STRING)
    fail("expected numeric condition");
  if (types[v] == REAL)
    return numeric(NE, v, result(IMM, 0, 0));
  return v;
}
