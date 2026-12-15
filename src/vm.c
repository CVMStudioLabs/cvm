#include "cvm.h"
#include "names.h"
#include "profile.h"
#include "sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef CVM_FRAMES
#define CVM_FRAMES 1024
#endif
static unsigned char memory[MEMORY];
static Word regs[MAX_REGS];
static Frame frames[CVM_FRAMES];
static void report(const CvmProfile *p) {
  Word i;
  fprintf(stderr,
          "instructions %lu\npeak_registers %lu\npeak_stack_bytes "
          "%lu\npeak_frames %lu\n",
          p->instructions, (unsigned long)p->registers,
          (unsigned long)p->stack_bytes, (unsigned long)p->frames);
  for (i = 0; i <= LAST_OPCODE; i++)
    if (p->opcodes[i])
      fprintf(stderr, "opcode %s %lu\n", opcode_names[i], p->opcodes[i]);
  for (i = 0; i < p->pc_capacity; i++)
    if (p->pc_counts[i])
      fprintf(stderr, "pc %lu %lu\n", (unsigned long)i, p->pc_counts[i]);
}
int main(int argc, char **argv) {
  int profiling = 0, detail = 0, i;
  HostOptions options = {0};
  Sim sim;
  const CvmHost *host = NULL;
  const char *usage = "usage: cvm [--target vm|sim|sim-f446re|sim-pico2] "
                      "[--console stdio|uart] "
                      "[--profile|--profile-pc] file.cvm\n";
  CvmProfile profile = {0};
  FILE *f;
  long n;
  unsigned char *image;
  const char *err;
  Cvm vm = {memory,     MEMORY, regs, MAX_REGS, frames,
            CVM_FRAMES, NULL,   NULL, NULL,     0};
  if (argc == 2 && !strcmp(argv[1], "--help")) {
    fputs(usage, stdout);
    return 0;
  }
  for (i = 1; i < argc - 1; i++) {
    if (!strcmp(argv[i], "--profile") || !strcmp(argv[i], "--profile-pc")) {
      profiling = 1;
      detail = !strcmp(argv[i], "--profile-pc");
    } else if (!host_option(argv, &i, &options)) {
      fputs(usage, stderr);
      return 2;
    }
  }
  if (i != argc - 1 || argv[i][0] == '-' ||
      (options.uart_console && !options.profile)) {
    fputs(usage, stderr);
    return 2;
  }
  host = hosted_init(&sim, &vm, &options, stdin);
  if (options.profile && !host) {
    fputs("invalid simulator board mapping\n", stderr);
    return 125;
  }
  f = fopen(argv[i], "rb");
  if (!f) {
    perror(argv[i]);
    return 125;
  }
  if (fseek(f, 0, SEEK_END) || (n = ftell(f)) < 16 ||
      (unsigned long)n > 20UL + MEMORY + 16UL * MAX_CODE || fseek(f, 0, SEEK_SET)) {
    fprintf(stderr, "cvm: invalid image size\n");
    fclose(f);
    return 125;
  }
  image = malloc((size_t)n);
  if (!image || fread(image, 1, (size_t)n, f) != (size_t)n) {
    fprintf(stderr, "cvm: cannot load image\n");
    fclose(f);
    free(image);
    return 125;
  }
  fclose(f);
  if (profiling) {
    if (detail) {
      /* Allocate one counter per instruction, excluding data and wide operands.
       */
      Word count = (Word)image[12] | ((Word)image[13] << 8) |
                   ((Word)image[14] << 16) | ((Word)image[15] << 24);
      profile.pc_capacity =
          count && count <= MAX_CODE && count <= (Word)n / 4 ? count : 1;
      profile.pc_counts = calloc(profile.pc_capacity, sizeof(unsigned long));
      if (!profile.pc_counts) {
        free(image);
        fprintf(stderr, "cvm: cannot allocate profile\n");
        return 125;
      }
    }
    err = cvm_run_profile_host(&vm, image, (size_t)n, &profile, host);
    report(&profile);
    free(profile.pc_counts);
  } else
    err = cvm_run_host(&vm, image, (size_t)n, host);
  free(image);
  if (err) {
    fprintf(stderr, "cvm: %s\n", err);
    return 125;
  }
  return (int)(vm.result & 255);
}
