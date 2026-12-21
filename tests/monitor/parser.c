/** @file Exercise fragmented input and recovery without a host or terminal. */
#include "monitor/monitor.h"
#include <string.h>
static int dispatch(void *ctx, int n, char **v) {
  ++*(int *)ctx;
  return n == 2 && !strcmp(v[0], "RUN") && !strcmp(v[1], "App") ? MON_OK
                                                                : MON_BAD;
}
int main(void) {
  int calls = 0, i;
  Monitor m = {0};
  const char *s = "  rUn\tApp ";
  m.context = &calls;
  m.dispatch = dispatch;
  while (*s)
    if (mon_feed(&m, *s++) != MON_MORE)
      return 1;
  if (mon_feed(&m, '\r') != MON_OK || mon_feed(&m, '\n') != MON_MORE)
    return 2;
  for (i = 0; i < MON_LINE; ++i)
    mon_feed(&m, 'A');
  if (mon_feed(&m, '\n') != MON_BAD)
    return 3;
  mon_feed(&m, 0);
  if (mon_feed(&m, '\n') != MON_BAD)
    return 4;
  s = "a b c d e f\nRUN App";
  while (*s)
    mon_feed(&m, *s++);
  return mon_feed(&m, '\n') != MON_OK || calls != 2;
}
