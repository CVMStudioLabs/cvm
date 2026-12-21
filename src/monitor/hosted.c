/** @file Hosted monitor adapter. Keep diagnostics off the reply stream. */
#include "monitor.h"
#include "tool_version.h"
#include <stdlib.h>

#define RAM 131072u
#define REGISTERS 2048u
#define FRAMES 256u
#define LIMIT 131072u
#define IS(s) (!strcmp(v[0], s))
static int prompt = 1;
static int dispatch(void *ctx, int n, char **v) {
  (void)ctx;
  if (n == 1 && IS("QUIT"))
    return MON_QUIT;
  if (n == 1 && IS("HELP"))
    puts("HELP INFO MEM QUIT");
  else if (n == 1 && IS("INFO"))
    printf("CVM %s hosted CVM1 CVM2 max_image=%lu\n", CVM_VERSION,
           (unsigned long)LIMIT);
  else if (n == 1 && IS("MEM"))
    printf("ram=%u registers=%u frames=%u\n", RAM, REGISTERS, FRAMES);
  else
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
  int c, rc;
  if (version_requested(argc, argv))
    return 0;
  if (argc == 2 && !strcmp(argv[1], "--batch"))
    prompt = 0;
  else if (argc != 1) {
    fputs("usage: cvmmon [--batch]\n", stderr);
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
