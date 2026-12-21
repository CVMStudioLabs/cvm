/** @file Transport-independent ASCII monitor command interpreter. */
#include "monitor.h"

int mon_command(Monitor *m, char *p) {
  char *args[MON_ARGS];
  int n = 0;
  while (*p) {
    while (*p == ' ' || *p == '\t')
      ++p;
    if (!*p)
      break;
    if (n == MON_ARGS)
      return MON_BAD;
    args[n++] = p;
    while (*p && *p != ' ' && *p != '\t') {
      if (*p < 32 || *p > 126)
        return MON_BAD;
      if (n == 1 && *p >= 'a' && *p <= 'z')
        *p -= 'a' - 'A';
      ++p;
    }
    if (*p)
      *p++ = 0;
  }
  return n ? m->dispatch(m->context, n, args) : MON_MORE;
}

int mon_feed(Monitor *m, int c) {
  if (c == '\r' || c == '\n') {
    int bad = m->invalid;
    m->line[m->used] = 0;
    m->used = m->invalid = 0;
    return bad ? MON_BAD : mon_command(m, m->line);
  }
  if ((c < 32 && c != '\t') || c > 126 || m->used >= MON_LINE - 1)
    m->invalid = 1;
  else if (!m->invalid)
    m->line[m->used++] = (char)c;
  return MON_MORE;
}
