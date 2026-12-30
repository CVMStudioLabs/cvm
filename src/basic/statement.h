/** @file Private BASIC statement routines. */
/** Close scopes before optimizing one complete function. */
static void finish(void) {
  int value;
  if (depth)
    unclosed();
  if (!returned) {
    int saved = row;
    if (automatic)
      row = last_line;
    emit(RET, result(IMM, 0, 0), 0, 0, NULL, 0);
    row = saved;
  }
  finish_bounds();
  if (debug) {
    char record[40];
    for (value = 0; value < variables; ++value) {
      if (!ids[value])
        continue;
      sprintf(record, "E %d", ids[value]);
      emit(DEBUG_RECORD, 0, 0, 0, record, 0);
    }
  }
  if (pico_limit && entry->c >= 131072u)
    fail("BASIC frame exceeds Pico 2 RAM");
  entry->a = registers;
  if (level && !errors)
    cvm_ir_optimize(entry, registers, compact);
  if (pico_limit && entry->a > 2048u)
    fail("BASIC function exceeds Pico 2 register budget");
  entry = NULL;
  ++functions;

  automatic = sub = 0;
}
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
  if (automatic && (!strcmp(keyword, "function") || !strcmp(keyword, "sub")))
    finish();
  if (!entry && strcmp(keyword, "function") && strcmp(keyword, "sub") &&
      strcmp(keyword, "option") && strcmp(keyword, "global")) {
    automatic = 1;
    registers = variables = returned = 0;
    signature("main", 0, 1);
    emit(LABEL, 0, 0, 0, "main", 1);
    entry = emit(ENTER, 0, 0, 0, NULL, 0);
    entry->function = "main";
  }
  if (!entry && !strcmp(keyword, "global")) {
    identifier(name);
    if (globals == LIMIT || global_index(name) >= 0)
      fail("invalid global");
    strcpy(global_names[globals++], name);
    if (word("as") && !word("integer"))
      fail("expected INTEGER");
  } else if (!entry && !strcmp(keyword, "option") && word("explicit"))
    strict = 1;
  else if (!entry) {
    sub = !strcmp(keyword, "sub");
    if (!sub && strcmp(keyword, "function"))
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
    signature(name, registers, 1);
    label = emit(LABEL, 0, 0, 0, name, col);
    arity_record(name, registers, 0);
    entry = emit(ENTER, 0, registers, 0, NULL, 0);
    entry->function = label->label;
    for (value = 0; value < variables; ++value)
      expose(value, 1);
  } else if (loop(keyword) || decision(keyword)) { /* Complete decision. */
  } else if (!strcmp(keyword, "end")) {
    if (!*cursor || *cursor == 39)
      fail(
          "expected END FUNCTION or END SUB (omit END in a top-level program)");
    identifier(name);
    if (strcmp(name, sub ? "sub" : "function") || (!sub && !returned))
      fail("expected RETURN before END FUNCTION");
    finish();
  } else if (returned)
    fail("expected END FUNCTION");
  else if (!strcmp(keyword, "return")) {
    value = sub ? result(IMM, 0, 0) : expression(0, 0);
    if (types[value] != INTEGER)
      fail("routine must return an integer");
    emit(RET, value, 0, 0, NULL, 0);
    returned = !depth;
  } else if (!strcmp(keyword, "call") ||
             (*cursor == '(' && graphics_signature(keyword) &&
              slot(keyword) < 0)) {
    int argv[LIMIT], n = 0;
    const char *argspec;
    if (!strcmp(keyword, "call"))
      identifier(name);
    else
      strcpy(name, keyword);
    argspec = graphics_signature(name);
    need('(');
    if (!take(')')) {
      do {
        if (n == LIMIT)
          fail("too many arguments");
        argv[n++] = expression(0, 0);
      } while (take(','));
      need(')');
    }
    if (argspec)
      graphics_call(name, argspec, argv, n);
    else {
      signature(name, n, 0);
      arity_record(name, n, col);
      call(name, col, argv, n);
    }
  } else if (device_call(keyword)) {
    device_statement(device_call(keyword));
  } else if (!strcmp(keyword, "input")) {
    input_line();
  } else if (!strcmp(keyword, "print")) {
    int newline = 1;
    for (;;) {
      spaces();
      if (!*cursor || *cursor == 39)
        break;
      value = expression(0, 0);
      spaces();
      if (types[value] == STRING && (!*cursor || *cursor == 39)) {
        result(PUTS, value, 0);
        newline = 0;
        break;
      }
      if (entry->c < 8)
        entry->c = 8;
      if (types[value] == REAL)
        call("cvm_b_print", col, &value, 1);
      else if (types[value] == FIXED) {
        args[0] = value;
        args[1] = result(IMM, 4, 0);
        call("fx_print", col, args, 2);
      } else {
        args[0] = literal(types[value] == STRING ? "%s" : "%d");
        args[1] = result(LOCAL, 4, 0);
        emit(STORE, value, args[1], 4, NULL, 0);
        call("printf", col, args, 2);
      }
      newline = 0;
      if (take(';'))
        continue;
      if (take(',')) {
        args[0] = result(IMM, 9, 0);
        result(OUT, args[0], 0);
        continue;
      }
      newline = 1;
      break;
    }
    if (newline) {
      args[0] = result(IMM, 10, 0);
      result(OUT, args[0], 0);
    }
  } else {
    int dim = !strcmp(keyword, "dim"), fixed = !strcmp(keyword, "const"), i;
    int type = -1;
    if (dim || fixed || !strcmp(keyword, "let"))
      identifier(name);
    else
      strcpy(name, keyword);
    if (take('$'))
      type = STRING;
    i = slot(name);
    if (dim && take('('))
      array_declaration(name);
    else if (i >= 0 && dimensions[i]) {
      int addr;
      need('(');
      addr = element(i, 0);
      need('=');
      value = expression(0, 0);
      if (types[value] != INTEGER)
        fail("expected integer");
      emit(STORE, value, addr, 4, NULL, 0);
    } else if (i < 0 && !dim && !fixed && global_index(name) >= 0) {
      need('=');
      value = expression(0, 0);
      if (types[value] != INTEGER)
        fail("global must be an integer");
      emit(STORE, value, global_address(global_index(name)), 4, NULL, 0);
    } else {
      if (i >= 0 && (dim || fixed))
        fail("duplicate declaration");
      if (i >= 0 && constant[i])
        fail("cannot assign constant");
      if (i < 0 && strict && !dim && !fixed)
        fail("declare variable with DIM");
      if (dim && word("as")) {
        if (word("string"))
          type = STRING;
        else if (word("double"))
          type = REAL;
        else if (word("fixed"))
          type = FIXED;
        else if (word("integer"))
          type = INTEGER;
        else
          fail("unknown type");
      }
      if (dim && !take('='))
        value = type == STRING ? literal("") : result(IMM, 0, 0);
      else {
        if (!dim)
          need('=');
        value = expression(0, 0);
      }
      if (i >= 0)
        type = kinds[i];
      if (type < 0)
        type = types[value];
      if (type != types[value])
        value = convert(value, type);
      if (type == STRING)
        value = join(value, literal(""));
      bind_name(name, value, 0);
      i = slot(name);
      kinds[i] = type;
      constant[i] = fixed;
      expose(i, 0);
    }
  }
  spaces();
  if (*cursor && *cursor != '\'')
    fail("unexpected text");
}
