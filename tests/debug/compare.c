/* Compare a continuous run with a paused one using the same immutable image. */
#include "debug.h"
#include <stdio.h>
#include <string.h>

static const unsigned char image[] = {
#include "counter.inc"
};
typedef struct {
  unsigned char memory[512], output[32];
  Word regs[128], used;
  Frame frames[8];
} Buffers;

static int write_byte(int c, void *ctx) {
  Buffers *b = ctx;
  if (b->used == sizeof b->output)
    return -1;
  b->output[b->used++] = (unsigned char)c;
  return c;
}

static int compare(Word frames) {
  Buffers a, b;
  Cvm first = {0}, second;
  CvmState state;
  const char *error;
  unsigned limit = 1000;
  memset(&a, 0, sizeof a);
  memset(&b, 0, sizeof b);
  first.memory = a.memory;
  first.memory_size = sizeof a.memory;
  first.regs = a.regs;
  first.register_count = 128;
  first.frames = a.frames;
  first.frame_count = frames;
  first.output = write_byte;
  first.context = &a;
  second = first;
  second.memory = b.memory;
  second.regs = b.regs;
  second.frames = b.frames;
  second.context = &b;

  error = cvm_run(&first, image, sizeof image);
  if (cvm_start(&state, &second, image, sizeof image) != CVM_READY)
    return 1;
  while (limit-- && cvm_step(&state) == CVM_READY) {
  }
  if (state.status != (frames ? CVM_HALTED : CVM_TRAPPED))
    return 1;
  if (frames ? (error != NULL || first.result != second.result)
             : (!error || !state.error || strcmp(error, state.error)))
    return 1;
  return a.used != b.used || memcmp(a.output, b.output, a.used) ||
         memcmp(a.memory, b.memory, sizeof a.memory);
}
int main(void) {
  if (compare(8) || compare(0)) {
    fputs("continuous and single-step runs disagree\n", stderr);
    return 1;
  }
  return 0;
}
