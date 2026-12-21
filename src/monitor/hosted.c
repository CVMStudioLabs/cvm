/** @file Hosted monitor adapter. Keep diagnostics off the reply stream. */
#include "monitor.h"
#include "tool_version.h"
#include <stdlib.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "poll.h"
#include "session.h"
#include "wire.h"
static int protocol;
#define IS(s) (!strcmp(v[0], s))
static int prompt = 1;
/** Format only fixed messages, checked names and machine words. */
static const char *request(int n, char **v) {
  strcpy(response, "OK");
  if (n == 1 && IS("HELP"))
    strcpy(response, "HELP INFO MEM DEVICES LOAD XMODEM VERIFY BEGIN WRITE "
                     "COMMIT CANCEL DIR DELETE AUTORUN RUN STATUS STOP PAUSE "
                     "CONTINUE RESET RESTART REBOOT INPUT READ CONSOLE DEBUG "
                     "BREAK STEP REGS QUIT");
  else if (n == 1 && IS("INFO"))
    sprintf(response, "CVM %s hosted CVM1 CVM2 MON1 sim-pico2 max_image=%lu",
            CVM_VERSION, (unsigned long)LIMIT);
  else if (n == 1 && IS("MEM"))
    sprintf(response, "ram=%u registers=%u frames=%u", RAM, REGISTERS, FRAMES);
  else if (n == 1 && IS("DIR")) {
    int i;
    response[0] = 0;
    for (i = 0; i < SLOTS; i++) {
      Slot *slot = &store.slots[i];
      if (slot->length)
        sprintf(response + strlen(response), "%s %lu%s\n", slot->name,
                (unsigned long)slot->length,
                store.boot == (unsigned)i + 1 ? " autorun" : "");
    }
    strcat(response, "END");
  } else if (IS("DELETE") || IS("AUTORUN")) {
    if (active() || n != 2 || !slot_change(&store, v[1], IS("DELETE")))
      return "cannot update directory";
  } else if (IS("LOAD") || IS("XMODEM") || IS("VERIFY") || IS("BEGIN") ||
             IS("WRITE") || IS("COMMIT") || IS("CANCEL")) {
    if (active())
      return "stop guest first";
    return transfer(n, v);
  } else
    return control(n, v);
  return NULL;
}
static int dispatch(void *ctx, int n, char **v) {
  const char *error;
  (void)ctx;
  if (protocol)
    return wire_request(n, v, request);
  if (n == 1 && IS("QUIT"))
    return MON_QUIT;
  error = request(n, v);
  if (error)
    printf("ERR %s\n", error);
  else
    puts(response);
  return MON_OK;
}
static void ready(void) {
  if (prompt)
    fputs("CVM> ", stdout);
  fflush(stdout);
}
int main(int argc, char **argv) {
  HostOptions options = {0};
  char *defaults[] = {"--target", "sim-pico2", NULL};
  int j = 0;
  Monitor m = {0};
  int c, rc, i, recovery = 0;
  const char *file = NULL, *agent = NULL;
#ifdef _WIN32
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
#endif
  if (version_requested(argc, argv))
    return 0;
  for (i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--agent") && i + 1 < argc)
      agent = argv[++i];
    else if (!strcmp(argv[i], "--ssd1306=0x3d"))
      options.oled_address = 0x3d;
    else if (!strcmp(argv[i], "--recovery"))
      recovery = 1;
    else if (!strcmp(argv[i], "--protocol")) {
      protocol = 1;
      prompt = 0;
    } else if (!strcmp(argv[i], "--batch"))
      prompt = 0;
    else if (!strcmp(argv[i], "--flash") && i + 1 < argc)
      file = argv[++i];
    else {
      fputs("usage: cvmmon [--batch|--protocol|--agent NAME] [--flash FILE] "
            "[--recovery] [--ssd1306=0x3d]\n",
            stderr);
      return 2;
    }
  }
  if (!store_open(file, &store)) {
    fputs("flash busy, unreadable or corrupt\n", stderr);
    return 2;
  }
  if (!host_option(defaults, &j, &options))
    return 2;
  options.with_tmp102 = options.with_oled = 1;
  options.tmp_celsius = 25;
  host = hosted_init(&sim, &vm, &options, NULL);
  if (!host)
    return 2;
  cvm_hal_uart(&sim.hal, NULL);
  if (agent)
    return monitor_agent(agent);
  m.dispatch = dispatch;
  if (prompt)
    puts("CVM hosted monitor " CVM_VERSION " | HELP for commands");
  setvbuf(stdin, NULL, _IONBF, 0);
  if (store.boot && !recovery) {
    const char *error = start_guest(store.slots[store.boot - 1].name);
    if (error)
      fprintf(stderr, "autorun: %s\n", error);
    tick();
  }
  ready();
  for (;;) {
    while (running && !waiting())
      tick();
    c = getchar();
    if (c == EOF)
      break;
    rc = mon_feed(&m, c);
    if (rc == MON_QUIT)
      break;
    if (rc == MON_BAD && protocol)
      wire_bad();
    else if (rc == MON_BAD)
      puts("ERR invalid command or arguments");
    if (c == '\n' || c == '\r') {
      tick();
      ready();
    }
  }
  return ferror(stdin) || ferror(stdout) ? 1 : 0;
}
