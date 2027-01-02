/* Hosted adapter. The transport uses stdin/stdout exclusively. */
#include "tool_version.h"
#include "debugger/agent.h"
#include "isa.h"
#include "sim.h"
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
static void reset(void *ctx) { sim_reset(ctx); }
int main(int argc, char **argv) {
  FILE *f;
  long n;
  int rc;
  unsigned char *image;
  Cvm vm = {ram,        MEMORY, regs, MAX_REGS, frames,
            CVM_FRAMES, NULL,   NULL, NULL,     0};
  CvmLink link = {NULL, input, output, flush, 0, NULL};
  HostOptions options = {0};
  int i;
  Sim sim;
  const CvmHost *host = NULL;
  if (version_requested(argc, argv))
    return 0;
  for (i = 1; i < argc - 1; ++i)
    if (!host_option(argv, &i, &options))
      return 2;
  if (options.files || i != argc - 1 || options.uart_console || (i > 1 && !options.profile)) {
    fputs("usage: cvmagent [--target sim|sim-feather|sim-f446re|sim-pico2|sim-esp32p4] [--tmp102 C] [--emc2101 C] [--ssd1306[=0x3c|0x3d]] "
          "[--replay FILE] image.cvm\n",
          stderr);
    return 2;
  }
  /* The debugger handles Ctrl-C between batches. */
  signal(SIGINT, SIG_IGN);
  if (options.profile) {
    host = hosted_init(&sim, &vm, &options, NULL);
    if (!host)
      return 125;
    /* Protocol stdout cannot be shared with raw UART output. */
    cvm_hal_uart(&sim.hal, NULL);
  } else {
    memset(&sim.hal, 0, sizeof sim.hal);
    sim.hal.host.natives = sim.hal.services;
    sim.hal.host.native_count = CVM_FIXED_MATH_OP + 1;
    sim.hal.host.context = &sim.hal;
    cvm_hal_fixed(&sim.hal, &vm);
    cvm_hal_float(&sim.hal, &vm);
    host = &sim.hal.host;
  }
  f = fopen(argv[i], "rb");
  if (!f) {
    perror(argv[i]);
    return 2;
  }
  if (fseek(f, 0, SEEK_END) || (n = ftell(f)) < 16 ||
      (unsigned long)n > 20UL + MEMORY + 16UL * MAX_CODE ||
      fseek(f, 0, SEEK_SET)) {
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
  rc = cvm_agent_host(&link, &vm, image, (size_t)n, host, options.profile ? reset : NULL,
                      &sim);
  free(image);
  return rc ? 125 : 0;
}
