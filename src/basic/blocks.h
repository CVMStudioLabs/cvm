/** @file Structured blocks lower to ordinary CVM1 branches. */
enum Kind { IF_BLOCK, SELECT_BLOCK };
typedef struct {
  int kind, done, other, value, seen;
} Block;
static Block blocks[64];
static int depth, serial;
/** Allocate a unique local destination within this object. */
static int label_id(void) { return ++serial; }
static void branch(int op, int r, int id) {
  char dest[32];
  sprintf(dest, ".basic%d", id);
  emit(op, r, 0, 0, dest, 0);
}
static void mark(int id) { branch(LABEL, 0, id); }
static void jump(int id) { branch(JMP, 0, id); }
static void unless(int value, int id) {
  branch(JNZ, result(EQ, value, result(IMM, 0, 0)), id);
}
static Block *begin_block(int kind) {
  Block *b;
  if (depth == 64)
    fail("block nesting exceeds 64");
  b = &blocks[depth++];
  memset(b, 0, sizeof *b);
  b->kind = kind;
  b->done = label_id();
  return b;
}
static Block *require_block(int kind) {
  if (!depth || blocks[depth - 1].kind != kind)
    fail("mismatched block");
  return &blocks[depth - 1];
}
/** Return zero when a statement belongs to the ordinary parser. */
static int decision(char *key) {
  Block *b;
  if (!strcmp(key, "if") || !strcmp(key, "elseif") || !strcmp(key, "else")) {
    if (!strcmp(key, "if"))
      b = begin_block(IF_BLOCK);
    else {
      b = require_block(IF_BLOCK);
      if (!b->other)
        fail("duplicate ELSE");
      jump(b->done);
      mark(b->other);
      b->other = 0;
      if (!strcmp(key, "else"))
        return 1;
    }
    b->other = label_id();
    unless(expression(0, 0), b->other);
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
      jump(b->done);
      mark(b->other);
    }
    b->seen = 1;
    b->other = 0;
    if (!word("else")) {
      b->other = label_id();
      unless(result(EQ, b->value, expression(0, 0)), b->other);
    }
  } else if (!strcmp(key, "end") && depth) {
    if (word("if"))
      b = require_block(IF_BLOCK);
    else if (word("select"))
      b = require_block(SELECT_BLOCK);
    else
      fail("unclosed block");
    if (b->other)
      mark(b->other);
    mark(b->done);
    --depth;
  } else
    return 0;
  return 1;
}
