/** @file Private BASIC scanner routines. */
#include <setjmp.h>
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
  while (isspace((unsigned char)*cursor))
    ++cursor;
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
  int n = 0;
  spaces();
  if (!isalpha((unsigned char)*cursor) && *cursor != '_')
    fail("expected identifier");
  while (isalnum((unsigned char)*cursor) || *cursor == '_') {
    if (n == 63)
      fail("identifier exceeds 63 characters");
    name[n++] = (char)tolower((unsigned char)*cursor++);
  }
  name[n] = 0;
}
/** Consume a whole keyword, preserving the cursor on mismatch. */
static int word(const char *text) {
  char *p;
  spaces();
  p = cursor;
  while (*text)
    if (tolower((unsigned char)*p++) != *text++)
      return 0;
  if (isalnum((unsigned char)*p) || *p == '_')
    return 0;
  cursor = p;
  return 1;
}
