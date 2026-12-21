/** @file Accept terminal commands and sequenced MON1 frames. */
#include "endpoint.h"
#include "session.h"
#include "wire.h"
static Monitor terminal;

static int dispatch(void *context, int n, char **v) {
  const char *error;
  (void)context;
  if (!strncmp(v[0], "MON1:", 5))
    return wire_request(n, v, request);
  wire_reset();
  if (n == 1 && !strcmp(v[0], "SYNC")) {
    cancel_upload();
    puts("MON1 READY");
    return MON_OK;
  }
  error = request(n, v);
  if (error)
    printf("ERR %s\n", error);
  else
    puts(response);
  return MON_OK;
}

void endpoint_feed(int c) {
  terminal.dispatch = dispatch;
  if (mon_feed(&terminal, c) == MON_BAD)
    wire_bad();
}

void endpoint_disconnect(void) {
  terminal.used = terminal.invalid = 0;
  wire_reset();
  cancel_upload();
  session_reset();
}
