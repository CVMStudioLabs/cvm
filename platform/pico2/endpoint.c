/** @file Accept terminal commands and sequenced MON1 frames. */
#include "endpoint.h"
#include "debugger/agent.h"
#include "session.h"
#include "wire.h"
static Monitor terminal;

static void reset_debug(void *context) {
  (void)context;
  reset_devices();
}

/** Switch the same USB connection to DBG1 for one verified RAM image. */
static void debug_ram(void) {
  CvmLink link = {NULL, debug_read, debug_write, debug_flush, 0, debug_wait};
  const Slot *slot = lookup_image("-");
  CvmState check;
  if (active() || !slot || prepare(&check, slot)) {
    puts("ERR stage an idle RAM image first");
    return;
  }
  cvm_agent_host(&link, &vm, slot->image, slot->length, host, reset_debug, NULL);
  debug_flush(NULL);
  session_reset();
}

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
  if (n == 1 && !strcmp(v[0], "DBG1")) {
    debug_ram();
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
