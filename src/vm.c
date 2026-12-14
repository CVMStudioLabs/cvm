#include "cvm.h"
#include "isa.h"
#include <stdio.h>
#include <stdlib.h>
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
int main(int argc, char **argv) {
  FILE *f;
  long n;
  unsigned char *image;
  const char *err;
  Cvm vm = {memory,     MEMORY, regs,   MAX_REGS, frames,
            CVM_FRAMES, input,  output, NULL,     0};
  if (argc != 2) {
    fprintf(stderr, "usage: cvm file.cvm\n");
    return 2;
  }
  f = fopen(argv[1], "rb");
  if (!f) {
    perror(argv[1]);
    return 125;
  }
  if (fseek(f, 0, SEEK_END) || (n = ftell(f)) < 16 ||
      n > 16L + MEMORY + 16L * MAX_CODE || fseek(f, 0, SEEK_SET)) {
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
  err = cvm_run(&vm, image, (size_t)n);
  free(image);
  if (err) {
    fprintf(stderr, "cvm: %s\n", err);
    return 125;
  }
  return (int)(vm.result & 255);
}
