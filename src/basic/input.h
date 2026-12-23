/** @file INPUT supports a literal prompt and a scalar destination. */
static void input_line(void) {
  char name[64];
  int i, v, type, args[2];
  if (take('"')) {
    v = quoted();
    need(';');
    args[0] = literal("%s");
    args[1] = result(LOCAL, reserve(4), 0);
    emit(STORE, v, args[1], 4, NULL, 0);
    call("printf", 0, args, 2);
  }
  identifier(name);
  i = slot(name);
  type = take('$') ? STRING : INTEGER;
  if (i < 0 && strict)
    fail("declare input variable");
  if (i >= 0) {
    if (constant[i] || dimensions[i])
      fail("expected writable scalar");
    type = kinds[i];
  }
  args[0] = result(LOCAL, reserve(256), 0);
  args[1] = result(IMM, type, 0);
  v = call("cvm_b_input", 0, args, 2);
  if (type == REAL)
    v = real_value(result(IMM, 0, 0), v);
  else if (type != STRING)
    v = call(type == FIXED ? "fx_from_string" : "atoi", 0, &v, 1);
  bind_name(name, v, 0);
  i = slot(name);
  kinds[i] = type;
  expose(i, 0);
}
