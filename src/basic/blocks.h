/** @file Structured blocks lower to ordinary CVM1 branches. */
enum Kind { IF_BLOCK, SELECT_BLOCK, FOR_BLOCK, WHILE_BLOCK, DO_BLOCK };
typedef struct {
  int unit_step;
  int opening, start, again, index, step, kind, done, other, value, seen;
} Block;
static Block blocks[64];
static int serial;
/** Allocate a unique local destination within this object. */
static int label_id(void) { return ++serial; }
static void branch(int op, int r, int id) {
  char dest[32];
  sprintf(dest, ".basic%d", id);
  emit(op, r, 0, 0, dest, 0);
}
static void mark(int id) { branch(LABEL, 0, id); }
static void jump(int id) { branch(JMP, 0, id); }
/** Attribute a synthetic jump over an unselected arm to its predecessor. */
static void skip_arm(int id) {
  int saved = row;
  row = last_line;
  jump(id);
  row = saved;
}
static void unless(int value, int id) {
  if (level == 2 && compact)
    branch(JZ, value, id);
  else
    branch(JNZ, result(EQ, value, result(IMM, 0, 0)), id);
}
static Block *begin_block(int kind) {
  Block *b = NULL;
  if (depth == 64)
    fail("block nesting exceeds 64");
  b = &blocks[depth++];
  memset(b, 0, sizeof *b);
  b->kind = kind;
  b->opening = row;
  b->done = label_id();
  return b;
}
static Block *require_block(int kind) {
  if (!depth || blocks[depth - 1].kind != kind)
    fail("mismatched block");
  return &blocks[depth - 1];
}
/** Name the missing terminator and its opening source line. */
static void unclosed(void) {
  static const char *ends[] = {"END IF", "END SELECT", "NEXT", "END WHILE",
                               "LOOP"};
  Block *b = &blocks[depth - 1];
  char msg[112];
  sprintf(msg, "unclosed block: expected %s for line %d", ends[b->kind],
          b->opening);
  fail(msg);
}
/** Return zero when a statement belongs to the ordinary parser. */
static int decision(char *key) {
  Block *b = NULL;
  if (!strcmp(key, "if") || !strcmp(key, "elseif") || !strcmp(key, "else")) {
    if (!strcmp(key, "if"))
      b = begin_block(IF_BLOCK);
    else {
      b = require_block(IF_BLOCK);
      if (!b->other)
        fail("duplicate ELSE");
      skip_arm(b->done);
      mark(b->other);
      b->other = 0;
      if (!strcmp(key, "else"))
        return 1;
    }
    b->other = label_id();
    unless(condition(expression(0, 0)), b->other);
    if (!word("then"))
      fail("expected THEN");
  } else if (!strcmp(key, "select")) {
    if (!word("case"))
      fail("expected CASE");
    b = begin_block(SELECT_BLOCK);
    b->value = expression(0, 0);
  } else if (!strcmp(key, "case")) {
    b = require_block(SELECT_BLOCK);
    if (b->seen) {
      if (!b->other)
        fail("CASE after ELSE");
      skip_arm(b->done);
      mark(b->other);
    }
    b->seen = 1;
    b->other = 0;
    if (!word("else")) {
      b->other = label_id();
      unless(equal_value(b->value, expression(0, 0)), b->other);
    }
  } else if (!strcmp(key, "end") && depth) {
    if (word("if"))
      b = require_block(IF_BLOCK);
    else if (word("select"))
      b = require_block(SELECT_BLOCK);
    else
      unclosed();
    if (b->other)
      mark(b->other);
    mark(b->done);
    --depth;
  } else
    return 0;
  return 1;
}
/** Emit counted loops, pretests and posttests with shared exit handling. */
static int loop(char *key) {
  Block *b = NULL;
  char name[64];
  int n, v, neg;
  if (!strcmp(key, "for")) {
    identifier(name);
    need('=');
    n = slot(name);
    if (n < 0 && strict)
      fail("declare loop variable");
    if (n >= 0 && (constant[n] || dimensions[n] || kinds[n]))
      fail("constant loop counter");
    v = expression(0, 0);
    if (types[v])
      fail("expected integer");
    bind_name(name, v, 0);
    n = slot(name);
    expose(n, 0);
    b = begin_block(FOR_BLOCK);
    b->index = n;
    if (!word("to"))
      fail("expected TO");
    b->value = expression(0, 0);
    if (word("step"))
      b->step = expression(0, 0);
    else {
      b->unit_step = level == 2;
      b->step = result(IMM, 1, 0);
    }
    if (types[b->step] || types[b->value])
      fail("expected integer loop bounds");
    if (!b->unit_step)
      unless(b->step, b->done);
    b->start = label_id();
    b->again = label_id();
    if (b->unit_step) {
      branch(JNZ, result(SLT, b->value, read_local(b->index)), b->done);
      mark(b->start);
      return 1;
    }
    mark(b->start);
    n = read_local(b->index);
    neg = result(SLT, b->step, result(IMM, 0, 0));
    v = result(AND, neg, result(SLT, n, b->value));
    branch(JNZ, v, b->done);
    v = result(AND, result(EQ, neg, result(IMM, 0, 0)),
               result(SLT, b->value, n));
    branch(JNZ, v, b->done);
  } else if (!strcmp(key, "next")) {
    b = require_block(FOR_BLOCK);
    spaces();
    if (isalpha((unsigned char)*cursor) || *cursor == '_') {
      identifier(name);
      if (slot(name) != b->index)
        fail("wrong NEXT counter");
    }
    mark(b->again);
    n = b->index;
    v = read_local(n);
    if (b->unit_step) {
      /* Test the old counter before adding one. On INT_MAX the increment
         still wraps visibly, but the loop cannot restart after wrapping. */
      int more = result(SLT, v, b->value);
      slots[n] = result(ADD, v, result(IMM, 1, 0));
      expose(n, 0);
      branch(JNZ, more, b->start);
    } else {
      slots[n] = result(ADD, v, b->step);
      expose(n, 0);
      branch(JNZ,
             result(XOR, result(SLT, slots[n], v),
                    result(SLT, b->step, result(IMM, 0, 0))),
             b->done);
      jump(b->start);
    }
    mark(b->done);
    --depth;
  } else if (!strcmp(key, "while") || !strcmp(key, "do")) {
    b = begin_block(key[0] == 'w' ? WHILE_BLOCK : DO_BLOCK);
    b->start = label_id();
    b->again = label_id();
    mark(b->start);
    if (b->kind == WHILE_BLOCK || word("while"))
      unless(condition(expression(0, 0)), b->done);
    else if (word("until"))
      branch(JNZ, condition(expression(0, 0)), b->done);
  } else if (!strcmp(key, "wend") || !strcmp(key, "loop") ||
             (!strcmp(key, "end") && word("while"))) {
    b = require_block(key[0] == 'l' ? DO_BLOCK : WHILE_BLOCK);
    mark(b->again);
    if (b->kind == DO_BLOCK && word("while"))
      branch(JNZ, condition(expression(0, 0)), b->start);
    else if (b->kind == DO_BLOCK && word("until"))
      unless(condition(expression(0, 0)), b->start);
    else
      jump(b->start);
    mark(b->done);
    --depth;
  } else if (!strcmp(key, "exit") || !strcmp(key, "continue")) {
    n = depth;
    while (n && blocks[n - 1].kind < FOR_BLOCK)
      --n;
    if (!n)
      fail("outside loop");
    b = &blocks[n - 1];
    word(b->kind == FOR_BLOCK ? "for" : b->kind == DO_BLOCK ? "do" : "while");
    jump(key[0] == 'e' ? b->done : b->again);
  } else
    return 0;
  return 1;
}
