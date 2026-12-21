/** @file Hosted monitor adapter. Keep diagnostics off the reply stream. */
#include "monitor.h"
#include "tool_version.h"
#include <stdlib.h>

#define RAM 131072u
#define REGISTERS 2048u
#define FRAMES 256u
#include "store.h"
static Store store;
#define IS(s) (!strcmp(v[0], s))
static int prompt = 1;
static int dispatch(void *ctx, int n, char **v) {
  (void)ctx;
  if (n == 1 && IS("QUIT"))
    return MON_QUIT;
  if (n == 1 && IS("HELP"))
    puts("HELP INFO MEM DIR DELETE AUTORUN QUIT");
  else if (n == 1 && IS("INFO"))
    printf("CVM %s hosted CVM1 CVM2 max_image=%lu\n", CVM_VERSION,
           (unsigned long)LIMIT);
  else if (n == 1 && IS("MEM"))
    printf("ram=%u registers=%u frames=%u\n", RAM, REGISTERS, FRAMES);
  else if (n == 1 && IS("DIR")) {
    int i;
    for (i = 0; i < SLOTS; i++) {
      Slot *slot = &store.slots[i];
      if (slot->length)
        printf("%s %lu%s\n", slot->name, (unsigned long)slot->length,
               store.boot == (unsigned)i + 1 ? " autorun" : "");
    }
    puts("END");
  } else if (n == 2 && (IS("DELETE") || IS("AUTORUN"))) {
    if (!slot_change(&store, v[1], IS("DELETE")))
      return MON_BAD;
    puts("OK");
  } else
    return MON_BAD;
  return MON_OK;
}
static void ready(void) {
  if (prompt)
    fputs("CVM> ", stdout);
  fflush(stdout);
}
int main(int argc, char **argv) {
  Monitor m = {0};
  int c, rc, i;
  const char *file = NULL;
  if (version_requested(argc, argv))
    return 0;
  for (i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--batch"))
      prompt = 0;
    else if (!strcmp(argv[i], "--flash") && i + 1 < argc)
      file = argv[++i];
    else {
      fputs("usage: cvmmon [--batch] [--flash FILE]\n", stderr);
      return 2;
    }
  }
  if (!store_open(file, &store)) {
    fputs("flash busy, unreadable or corrupt\n", stderr);
    return 2;
  }
  m.dispatch = dispatch;
  if (prompt)
    puts("CVM hosted monitor " CVM_VERSION " | HELP for commands");
  ready();
  while ((c = getchar()) != EOF) {
    rc = mon_feed(&m, c);
    if (rc == MON_QUIT)
      break;
    if (rc == MON_BAD)
      puts("ERR invalid command or arguments");
    if (c == '\n' || c == '\r')
      ready();
  }
  return ferror(stdin) || ferror(stdout) ? 1 : 0;
}
