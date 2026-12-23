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
/** Check a library argument list before calling the linked guest code. */
static int library_call(char *name, int *a, int n) {
  static const struct {
    const char *name, *types;
    char *target;
  } table[] = {{"fileopen", "iss", "cvm_b_open"},
               {"fileclose", "i", "cvm_b_close"},
               {"writeline", "is", "cvm_b_write"},
               {"readline", "i", "cvm_b_read"},
               {"eof", "i", "cvm_b_eof"},
               {"abs", "i", "abs"},
               {"rand", "", "rand"},
               {NULL, NULL, NULL}};
  static const char *math_names[] = {"sqrt", "sin", "cos", "log", "exp"};
  int i, j, args[3];
  for (i = 0; table[i].name; i++)
    if (!strcmp(name, table[i].name)) {
      if ((int)strlen(table[i].types) != n)
        fail("wrong argument count");
      for (j = 0; j < n; j++)
        if (types[a[j]] != (table[i].types[j] == 's' ? STRING : INTEGER))
          fail("wrong argument type");
      if (!strcmp(name, "readline")) {
        a[n++] = result(LOCAL, reserve(256), 0);
        return typed(call(table[i].target, 0, a, n), STRING);
      }
      return call(table[i].target, 0, a, n);
    }
  for (i = 0; i < 5; i++)
    if (!strcmp(name, math_names[i])) {
      if (n != 1)
        fail("expected one number");
      args[0] = result(LOCAL, reserve(8), 0);
      args[1] = convert(a[0], REAL);
      args[2] = result(IMM, i, 0);
      return typed(call("cvm_b_math", 0, args, 3), REAL);
    }
  return -1;
}
