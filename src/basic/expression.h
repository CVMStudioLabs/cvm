/** @file Private BASIC expression routines. */
static int expression(int precedence, int depth);
static int atom(int depth) {
  int args[LIMIT], n = 0, col, i;
  Word value = 0, digit;
  char name[64];
  if (take('(')) {
    i = expression(0, depth + 1);
    need(')');
    return i;
  }
  if (take('-')) {
    i = expression(3, depth + 1);
    return result(SUB, result(IMM, 0, 0), i);
  }
  if (isdigit((unsigned char)*cursor)) {
    do {
      digit = *cursor++ - '0';
      if (value > ((Word)-1 - digit) / 10)
        fail("integer out of range");
      value = value * 10 + digit;
    } while (isdigit((unsigned char)*cursor));
    return result(IMM, value, 0);
  }
  col = (int)(cursor - line) + 1;
  identifier(name);
  if (take('(')) {
    if (!take(')')) {
      do {
        if (n == LIMIT)
          fail("too many arguments");
        args[n++] = expression(0, depth + 1);
      } while (take(','));
      need(')');
    }
    return call(name, col, args, n);
  }
  i = slot(name);
  if (i < 0)
    fail("undefined variable");
  return slots[i];
}
static int expression(int precedence, int depth) {
  int a, b, op, rank;
  if (depth > 64)
    fail("expression too deep");
  a = atom(depth);
  for (;;) {
    spaces();
    switch (*cursor) {
    case '+':
      op = ADD;
      rank = 1;
      break;
    case '-':
      op = SUB;
      rank = 1;
      break;
    case '*':
      op = MUL;
      rank = 2;
      break;
    case '/':
      op = SDIV;
      rank = 2;
      break;
    default:
      return a;
    }
    if (rank <= precedence)
      return a;
    ++cursor;
    b = expression(rank, depth + 1);
    a = result(op, a, b);
  }
}
