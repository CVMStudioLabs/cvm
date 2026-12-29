/** @file BASIC lexical lookahead independent of parser and recovery state. */
#include "../token_span.h"
#include <stddef.h>
#include <string.h>

typedef struct {
  char *start, *end;
} BasicToken;

/** Scan one name, decimal, quoted text or punctuation token. */
static BasicToken basic_token(char *input) {
  BasicToken token;
  char *p = token_start(input);
  token.start = p;
  if (isdigit((unsigned char)*p)) {
    while (isdigit((unsigned char)*p))
      ++p;
    if (*p == '.') {
      ++p;
      while (isdigit((unsigned char)*p))
        ++p;
    }
  } else if (*p == '"') {
    ++p;
    while (*p) {
      if (*p++ == '"') {
        if (*p != '"')
          break;
        ++p;
      }
    }
  } else {
    p = identifier_end(p);
    if (p == token.start && *p)
      ++p;
  }
  token.end = p;
  return token;
}

/** Compare a complete token without consuming a keyword prefix. */
static int basic_matches(BasicToken t, const char *word) {
  while (t.start < t.end && *word)
    if (tolower((unsigned char)*t.start++) != *word++)
      return 0;
  return t.start == t.end && !*word;
}
