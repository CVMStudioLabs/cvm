/** @file Non-owning token boundaries common to C and BASIC. */
#ifndef CVM_TOKEN_SPAN_H
#define CVM_TOKEN_SPAN_H
#include <ctype.h>

/** Skip whitespace without changing the caller's cursor. */
static char *token_start(char *p) {
  while (isspace((unsigned char)*p))
    ++p;
  return p;
}

/** Return the exclusive end, or the same pointer on mismatch. */
static char *identifier_end(char *p) {
  if (isalpha((unsigned char)*p) || *p == '_')
    while (isalnum((unsigned char)*p) || *p == '_')
      ++p;
  return p;
}
#endif
