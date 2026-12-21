/** @file Cache the last reply so a delayed acknowledgement never repeats a
 * write. */
#include "wire.h"
#include "session.h"
#include <string.h>
void wire_bad(void) { puts("MON1:0 ERR 6672616d65"); }
static void send_reply(Word id, const char *error) {
  const unsigned char *p = (const unsigned char *)(error ? error : response);
  static const char hex[] = "0123456789abcdef";
  static char line[2 * RESPONSE + 32];
  char *out = line + sprintf(line, "MON1:%lu %s ", (unsigned long)id,
                             error ? "ERR" : "OK");
  while (*p) {
    *out++ = hex[*p >> 4];
    *out++ = hex[*p++ & 15];
  }
  *out = 0;
  puts(line);
}
static Word last;
void wire_reset(void) { last = 0; }
int wire_request(int n, char **v, Request request) {
  static char previous[MON_LINE];
  static const char *failure;
  static char command[MON_LINE];
  Word id;
  int i;
  if (n < 2 || strncmp(v[0], "MON1:", 5) || !number(v[0] + 5, &id) || !id)
    return MON_BAD;
  command[0] = 0;
  for (i = 1; i < n; i++) {
    if (i > 1)
      strcat(command, " ");
    strcat(command, v[i]);
  }
  if (id == last && !strcmp(command, previous))
    send_reply(id, failure);
  else if (id <= last)
    send_reply(id, "stale request");
  else {
    last = id;
    strcpy(previous, command);
    if (!strcmp(v[1], "LOAD") || !strcmp(v[1], "XMODEM") ||
        !strcmp(v[1], "CONSOLE"))
      failure = "shell only";
    else
      failure = request(n - 1, v + 1);
    send_reply(id, failure);
  }
  return MON_OK;
}
