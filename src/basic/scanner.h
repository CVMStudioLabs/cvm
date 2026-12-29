/** @file Private BASIC scanner routines. */
#include <setjmp.h>
#include "tokens.h"
static jmp_buf recovery;
static int recovering, errors;
static void fail(const char *message) {
  fprintf(stderr, "%s:%d:%d: error: %s\n", path, row, (int)(cursor - line) + 1,
          message);
  if (recovering && ++errors < 20)
    longjmp(recovery, 1);
  exit(1);
}
static void spaces(void) {
  cursor = token_start(cursor);
}
static int take(char c) {
  spaces();
  if (*cursor != c)
    return 0;
  ++cursor;
  return 1;
}
static void need(char c) {
  if (!take(c)) {
    char msg[] = "expected X";
    msg[9] = c;
    fail(msg);
  }
}
static void identifier(char *name) {
  BasicToken t = basic_token(cursor);
  cursor = t.start;
  if (!isalpha((unsigned char)*cursor) && *cursor != '_')
    fail("expected identifier");
  if (t.end - cursor > 63) {
    cursor += 63;
    fail("identifier exceeds 63 characters");
  }
  while (cursor < t.end)
    *name++ = (char)tolower((unsigned char)*cursor++);
  *name = 0;
}
/** Consume a whole keyword, preserving the token on mismatch. */
static int word(const char *text) {
  BasicToken t = basic_token(cursor);
  cursor = t.start;
  if (!basic_matches(t, text))
    return 0;
  cursor = t.end;
  return 1;
}
