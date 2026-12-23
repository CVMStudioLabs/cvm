/** @file Type checks for BASIC library calls. */
static int text_call(char *name, int *a, int n) {
  int args[4], right = !strcmp(name, "right"), mid = !strcmp(name, "mid");
  if (!strcmp(name, "len") || !strcmp(name, "val")) {
    if (n != 1 || types[a[0]] != STRING)
      fail("expected one string");
    return call(name[0] == 'l' ? "strlen" : "atoi", 0, a, n);
  }
  if (!strcmp(name, "instr")) {
    if (n != 2 || types[a[0]] != STRING || types[a[1]] != STRING)
      fail("expected two strings");
    return call("cvm_b_find", 0, a, n);
  }
  if (!strcmp(name, "str")) {
    if (n != 1 || types[a[0]])
      fail("expected one integer");
    args[0] = result(LOCAL, reserve(256), 0);
    args[1] = a[0];
    return typed(call("cvm_b_str", 0, args, 2), STRING);
  }
  if (mid || right || !strcmp(name, "left")) {
    if ((n != 2 && !(mid && n == 3)) || types[a[0]] != STRING || types[a[1]] ||
        (n == 3 && types[a[2]]))
      fail("expected string and integer positions");
    args[0] = result(LOCAL, reserve(256), 0);
    args[1] = a[0];
    args[2] = mid ? a[1] : result(IMM, right ? (Word)-1 : 1, 0);
    args[3] = mid ? (n == 3 ? a[2] : result(IMM, 255, 0)) : a[1];
    return typed(call("cvm_b_slice", 0, args, 4), STRING);
  }
  return -1;
}
