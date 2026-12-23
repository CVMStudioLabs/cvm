/** @file Private BASIC expression routines. */
static int expression(int precedence, int depth);
#include "arrays.h"
static int atom(int depth) {
  int args[LIMIT], n = 0, col, i;
  Word value = 0, digit;
  char name[64];
  if (take('"'))
    return quoted();
  if (take('(')) {
    i = expression(0, depth + 1);
    need(')');
    return i;
  }
  if (word("not")) {
    i = expression(3, depth + 1);
    return result(EQ, i, result(IMM, 0, 0));
  }
  if (take('-')) {
    i = expression(7, depth + 1);
    if (types[i] == STRING)
      fail("expected number");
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
  i = slot(name);
  if (i >= 0 && dimensions[i]) {
    need('(');
    return result(LOAD, element(i, depth), 4);
  }
  take('$');
  if (take('(')) {
    if (!take(')')) {
      do {
        if (n == LIMIT)
          fail("too many arguments");
        args[n++] = expression(0, depth + 1);
      } while (take(','));
      need(')');
    }
    signature(name, n, 0);
    return call(name, col, args, n);
  }
  i = slot(name);
  if (i < 0 && global_index(name) >= 0)
    return result(LOAD, global_address(global_index(name)), 4);
  if (i < 0)
    fail("undefined variable");
  return typed(result(LOAD, result(LOCAL, offsets[i], 0), 4), kinds[i]);
}
static int expression(int precedence, int depth) {
  int a, b, op, rank, swap;
  char *save;
  if (depth > 64)
    fail("expression too deep");
  a = atom(depth);
  for (;;) {
    save = cursor;
    swap = 0;
    rank = 4;
    if (word("or")) {
      op = OR;
      rank = 1;
    } else if (word("xor")) {
      op = XOR;
      rank = 2;
    } else if (word("and")) {
      op = AND;
      rank = 3;
    } else if (take('='))
      op = EQ;
    else if (take('<'))
      op = take('>') ? NE : take('=') ? SLE : SLT;
    else if (take('>')) {
      swap = 1;
      op = take('=') ? SLE : SLT;
    } else if (take('+')) {
      op = ADD;
      rank = 5;
    } else if (take('-')) {
      op = SUB;
      rank = 5;
    } else if (take('*')) {
      op = MUL;
      rank = 6;
    } else if (take('/')) {
      op = SDIV;
      rank = 6;
    } else if (word("mod")) {
      op = SREM;
      rank = 6;
    } else
      return a;
    if (rank <= precedence) {
      cursor = save;
      return a;
    }
    b = expression(rank, depth + 1);
    if (types[a] == STRING || types[b] == STRING) {
      int args[2];
      if (types[a] != types[b])
        fail("mixed string and number");
      if (op == ADD) {
        a = join(a, b);
        continue;
      }
      if (rank != 4)
        fail("invalid string operator");
      args[0] = a;
      args[1] = b;
      a = call("strcmp", 0, args, 2);
      b = result(IMM, 0, 0);
    }
    if (rank < 4) {
      a = result(NE, a, result(IMM, 0, 0));
      b = result(NE, b, result(IMM, 0, 0));
    }
    a = swap ? result(op, b, a) : result(op, a, b);
  }
}
