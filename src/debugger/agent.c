#include "../cvm_devices.h"
#include "../isa.h"
#include "wire.h"
#include <string.h>

static int input(void *ctx) {
  CvmLink *l = ctx;
  Word ch;
  send_byte(l, 'I');
  flush_link(l);
  ch = receive_word(l);
  return ch > 255 ? -1 : (int)ch;
}
static int output(int c, void *ctx) {
  CvmLink *l = ctx;
  send_byte(l, 'O');
  send_byte(l, c);
  return l->failed ? -1 : c;
}
static void report(CvmLink *l, CvmState *s, Word executed) {
  Word i, live = s->base + s->count + (s->entering ? 0 : s->nargs);
  const char *message = s->error ? s->error : "";
  send_byte(l, 'S');
  send_word(l, executed);
  send_word(l, s->status);
  send_word(l, s->pc);
  send_word(l, s->base);
  send_word(l, s->count);
  send_word(l, s->sp);
  send_word(l, s->depth);
  send_word(l, s->nargs);
  send_word(l, s->entering);
  send_word(l, s->vm->result);
  do {
    send_byte(l, *message);
  } while (*message++);
  for (i = 0; i < live; i++)
    send_word(l, s->vm->regs[i]);
  for (i = 0; i < s->depth; i++) {
    const Frame *f = s->vm->frames + i;
    send_word(l, f->pc);
    send_word(l, f->base);
    send_word(l, f->count);
    send_word(l, f->sp);
    send_word(l, f->dest);
  }
  flush_link(l);
}
/* Report ordinary stores and the HAL operations that update RAM. Capture
   operands before stepping so aliases cannot change the reported range. */
static void advance(CvmLink *l, CvmState *s) {
  CvmInstruction ins;
  Word addr = 0, n = 0, i, *r = s->vm->regs + s->base;
  int decoded = !cvm_decode(s, s->pc, &ins);
  if (decoded && ins.b < s->count && ins.a < s->count) {
    if (ins.op == STORE) {
      addr = r[ins.b];
      n = ins.c;
    } else if ((ins.op == COPY || ins.op == FILL) && ins.c < s->count) {
      addr = r[ins.a];
      n = r[ins.c];
    }
  }
  if (s->host && decoded && !s->entering && ins.op == NATIVE &&
      ins.c == s->nargs) {
    if (ins.b == CVM_I2C_RECEIVE && ins.c == 4)
      addr = r[s->count + 2];
    else if (ins.b == CVM_EVENT_POLL && ins.c == 1)
      addr = r[s->count];
  }
  if (cvm_step(s) != CVM_READY)
    return;
  if (s->host && decoded && ins.op == NATIVE) {
    if (ins.b == CVM_I2C_RECEIVE && ins.c == 4)
      n = r[ins.a] >> 8;
    if (ins.b == CVM_EVENT_POLL && ins.c == 1 && r[ins.a])
      n = CVM_EVENT_BYTES;
  }
  if (n && addr && addr < s->vm->memory_size &&
      n <= s->vm->memory_size - addr) {
    send_byte(l, 'M');
    send_word(l, addr);
    send_word(l, n);
    for (i = 0; i < n && !l->failed; i++)
      send_byte(l, s->vm->memory[addr + i]);
  }
}
static int serve(CvmLink *l, Cvm *vm, const unsigned char *image, size_t length,
                 const CvmHost *host, void (*reset)(void *), void *context) {
  CvmState s;
  Word stops[AGENT_STOPS];
  int command, started = 0;
  send_word(l, WIRE_VERSION);
  send_word(l, cvm_checksum(image, length));
  send_word(l, vm->memory_size);
  send_word(l, vm->register_count);
  send_word(l, vm->frame_count);
  flush_link(l);
  while (!l->failed) {
    command = receive(l);
    if (command == 'Q')
      return 0;
    if (command == 'R') {
      memset(vm->memory, 0, vm->memory_size);
      vm->result = 0;
      if (reset)
        reset(context);
      cvm_start_host(&s, vm, image, length, host);
      started = 1;
      report(l, &s, 0);
    } else if (started && command == 'W') {
      Word offset = receive_word(l), n = receive_word(l), i;
      unsigned char data[4];
      if (!offset || offset >= vm->memory_size || !n || n > 4 ||
          n > vm->memory_size - offset)
        return -1;
      for (i = 0; i < n; i++)
        data[i] = (unsigned char)receive(l);
      if (l->failed)
        return -1;
      memcpy(vm->memory + offset, data, n);
      send_byte(l, 'K');
      flush_link(l);
    } else if (started && command == 'C') {
      Word limit = receive_word(l), count = receive_word(l), i, done = 0;
      if (!limit || limit > BATCH || count > AGENT_STOPS)
        return -1;
      for (i = 0; i < count; i++)
        stops[i] = receive_word(l);
      while (!l->failed && done < limit && s.status == CVM_READY) {
        advance(l, &s);
        if (l->wait && l->wait(l->context) < 0)
          return -1;
        ++done;
        for (i = 0; i < count && stops[i] != s.pc; i++) {
        }
        if (i < count)
          break;
      }
      report(l, &s, done);
    } else
      return -1;
  }
  return -1;
}
int cvm_agent(CvmLink *l, Cvm *vm, const unsigned char *image, size_t length) {
  return cvm_agent_host(l, vm, image, length, NULL, NULL, NULL);
}
int cvm_agent_host(CvmLink *l, Cvm *vm, const unsigned char *image,
                   size_t length, const CvmHost *host, void (*reset)(void *),
                   void *context) {
  Cvm target = *vm;
  target.input = input;
  target.output = output;
  target.context = l;
  return serve(l, &target, image, length, host, reset, context);
}
