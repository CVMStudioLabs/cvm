#include "hal.h"

static int read_byte(void *ctx) {
  CvmBufferConsole *b = ctx;
  if (!b->input || b->position >= b->length)
    return -1;
  return b->input[b->position++];
}

static int write_byte(int ch, void *ctx) {
  CvmBufferConsole *b = ctx;
  if (!b->output || b->used >= b->capacity)
    return -1;
  b->output[b->used++] = (unsigned char)ch;
  return ch;
}

void cvm_console_buffer(Cvm *vm, CvmBufferConsole *buffer) {
  vm->context = buffer;
  vm->input = buffer ? read_byte : NULL;
  vm->output = buffer ? write_byte : NULL;
}
