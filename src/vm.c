#include "cvm.h"
#include "profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef CVM_FRAMES
#define CVM_FRAMES 1024
#endif
static unsigned char memory[MEMORY];
static Word regs[MAX_REGS];
static Frame frames[CVM_FRAMES];
static int input(void *ctx) {
  (void)ctx;
  return getchar();
}
static int output(int ch, void *ctx) {
  (void)ctx;
  return putchar(ch);
}
static void report(const CvmProfile *p) {
  static const char *names[] = {
      "ENTER", "IMM",   "MOV",  "LOCAL", "LOAD", "STORE", "COPY",  "FILL",
      "ADD",   "SUB",   "MUL",  "UDIV",  "SDIV", "UREM",  "SREM",  "AND",
      "OR",    "XOR",   "SHL",  "SHR",   "SAR",  "EQ",    "NE",    "ULT",
      "ULE",   "SLT",   "SLE",  "JMP",   "JNZ",  "PUSH",  "CALL",  "RET",
      "OUT",   "IN",    "PUTS", "ADDI",  "SUBI", "MULI",  "UDIVI", "SDIVI",
      "UREMI", "SREMI", "ANDI", "ORI",   "XORI", "SHLI",  "SHRI",  "SARI",
      "EQI",   "NEI",   "ULTI", "ULEI",  "SLTI", "SLEI",  "JZ",    "BGEI",
      "BGEUI", "CALLD", "CALL1"};
  Word i;
  fprintf(stderr,
          "instructions %lu\npeak_registers %lu\npeak_stack_bytes "
          "%lu\npeak_frames %lu\n",
          p->instructions, (unsigned long)p->registers,
          (unsigned long)p->stack_bytes, (unsigned long)p->frames);
  for (i = 0; i <= LAST_OPCODE; i++)
    if (p->opcodes[i])
      fprintf(stderr, "opcode %s %lu\n", names[i], p->opcodes[i]);
  for (i = 0; i < p->pc_capacity; i++)
    if (p->pc_counts[i])
      fprintf(stderr, "pc %lu %lu\n", (unsigned long)i, p->pc_counts[i]);
}
int main(int argc, char **argv) {
  int profiling = 0, detail = 0;
  CvmProfile profile = {0};
  FILE *f;
  long n;
  unsigned char *image;
  const char *err;
  Cvm vm = {memory,     MEMORY, regs,   MAX_REGS, frames,
            CVM_FRAMES, input,  output, NULL,     0};
  if (argc == 3 &&
      (!strcmp(argv[1], "--profile") || !strcmp(argv[1], "--profile-pc"))) {
    profiling = 1;
    detail = !strcmp(argv[1], "--profile-pc");
    argv++;
    argc--;
  }
  if (argc != 2) {
    fprintf(stderr, "usage: cvm [--profile|--profile-pc] file.cvm\n");
    return 2;
  }
  f = fopen(argv[1], "rb");
  if (!f) {
    perror(argv[1]);
    return 125;
  }
  if (fseek(f, 0, SEEK_END) || (n = ftell(f)) < 16 ||
      n > 20L + MEMORY + 16L * MAX_CODE || fseek(f, 0, SEEK_SET)) {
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
    err = cvm_run_profile(&vm, image, (size_t)n, &profile);
    report(&profile);
    free(profile.pc_counts);
  } else
    err = cvm_run(&vm, image, (size_t)n);
  free(image);
  if (err) {
    fprintf(stderr, "cvm: %s\n", err);
    return 125;
  }
  return (int)(vm.result & 255);
}
