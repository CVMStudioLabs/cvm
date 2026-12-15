/* Hosted adapter. The transport uses stdin/stdout exclusively. */
#include "debugger/agent.h"
#include "isa.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#ifndef CVM_FRAMES
#define CVM_FRAMES 1024
#endif
static unsigned char ram[MEMORY];
static Word regs[MAX_REGS];
static Frame frames[CVM_FRAMES];
static int input(void *ctx) {
  (void)ctx;
  return getchar();
}
static int output(int c, void *ctx) {
  (void)ctx;
  return putchar(c);
}
static int flush(void *ctx) {
  (void)ctx;
  return fflush(stdout);
}
int main(int argc, char **argv) {
  FILE *f;
  long n;
  int rc;
  unsigned char *image;
  Cvm vm = {ram,        MEMORY, regs, MAX_REGS, frames,
            CVM_FRAMES, NULL,   NULL, NULL,     0};
  CvmLink link = {NULL, input, output, flush, 0};
  if (argc != 2) {
    fputs("usage: cvmagent image.cvm\n", stderr);
    return 2;
  }
  /* The debugger handles Ctrl-C between batches. */
  signal(SIGINT, SIG_IGN);
  f = fopen(argv[1], "rb");
  if (!f) {
    perror(argv[1]);
    return 2;
  }
  if (fseek(f, 0, SEEK_END) || (n = ftell(f)) < 16 ||
      (unsigned long)n > 20UL + MEMORY + 16UL * MAX_CODE || fseek(f, 0, SEEK_SET)) {
    fclose(f);
    return 125;
  }
  image = malloc((size_t)n);
  if (!image || fread(image, 1, (size_t)n, f) != (size_t)n) {
    fclose(f);
    free(image);
    return 125;
  }
  fclose(f);
  rc = cvm_agent(&link, &vm, image, (size_t)n);
  free(image);
  return rc ? 125 : 0;
}
