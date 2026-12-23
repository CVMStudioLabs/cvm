/** @file Private BASIC symbols routines. */
static int strict, constant[LIMIT];
static int slots[LIMIT], ids[LIMIT], next_id;
static int slot(char *name) {
  int i;
  for (i = 0; i < variables; ++i)
    if (!strcmp(names[i], name))
      return i;
  return -1;
}
static void bind_name(char *name, int reg, int parameter) {
  int i = slot(name);
  if (i < 0) {
    if (variables == LIMIT)
      fail("too many variables");
    i = variables++;
    ids[i] = 0;
    constant[i] = 0;
    strcpy(names[i], name);
  } else if (parameter)
    fail("duplicate parameter");
  slots[i] = reg;
}
