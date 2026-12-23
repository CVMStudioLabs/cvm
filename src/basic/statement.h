/** @file Private BASIC statement routines. */
static void statement(void) {
  char keyword[64], name[64], parameter[64];
  int col, args[2], value;
  Record *label;
  spaces();
  if (!*cursor || *cursor == '\'')
    return;
  identifier(keyword);
  spaces();
  col = (int)(cursor - line) + 1;
  if (!strcmp(keyword, "rem"))
    return;
  if (!entry && !strcmp(keyword, "option") && word("explicit"))
    strict = 1;
  else if (!entry) {
    if (strcmp(keyword, "function"))
      fail("expected FUNCTION");
    identifier(name);
    need('(');
    registers = variables = returned = 0;
    if (!take(')')) {
      do {
        identifier(parameter);
        bind_name(parameter, registers++, 1);
      } while (take(','));
      need(')');
    }
    if (!strcmp(name, "main") && registers)
      fail("MAIN takes no arguments");
    label = emit(LABEL, 0, 0, 0, name, col);
    entry = emit(ENTER, 0, registers, 0, NULL, 0);
    entry->function = label->label;
    for (value = 0; value < variables; ++value)
      expose(value, 1);
  } else if (loop(keyword) || decision(keyword)) { /* Complete decision. */
  } else if (!strcmp(keyword, "end")) {
    identifier(name);
    if (strcmp(name, "function") || !returned)
      fail("expected RETURN before END FUNCTION");
    if (debug) {
      char record[40];
      for (value = 0; value < variables; ++value) {
        sprintf(record, "E %d", ids[value]);
        emit(DEBUG_RECORD, 0, 0, 0, record, 0);
      }
    }
    entry->a = registers;
    if (level)
      cvm_ir_optimize(entry, registers, compact);
    entry = NULL;
    ++functions;
  } else if (returned)
    fail("expected END FUNCTION");
  else if (!strcmp(keyword, "return")) {
    value = expression(0, 0);
    emit(RET, value, 0, 0, NULL, 0);
    returned = !depth;
  } else if (!strcmp(keyword, "print")) {
    /* CVM variadic arguments occupy consecutive words in caller memory. */
    value = expression(0, 0);
    uses_print = 1;
    if (!entry->c)
      entry->c = 4;
    args[0] = address_of(".basic_number", 0);
    args[1] = result(LOCAL, 4, 0);
    emit(STORE, value, args[1], 4, NULL, 0);
    call("printf", col, args, 2);
  } else {
    int dim = !strcmp(keyword, "dim"), fixed = !strcmp(keyword, "const"), i;
    if (dim || fixed || !strcmp(keyword, "let"))
      identifier(name);
    else
      strcpy(name, keyword);
    i = slot(name);
    if (i >= 0 && (dim || fixed))
      fail("duplicate declaration");
    if (i >= 0 && constant[i])
      fail("cannot assign constant");
    if (i < 0 && strict && !dim && !fixed)
      fail("declare variable with DIM");
    if (dim && word("as") && !word("integer"))
      fail("expected INTEGER");
    if (dim && !take('='))
      value = result(IMM, 0, 0);
    else {
      if (!dim)
        need('=');
      value = expression(0, 0);
    }
    bind_name(name, value, 0);
    i = slot(name);
    constant[i] = fixed;
    expose(i, 0);
  }
  spaces();
  if (*cursor && *cursor != '\'')
    fail("unexpected text");
}
