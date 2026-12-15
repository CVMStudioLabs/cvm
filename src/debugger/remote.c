#include "remote.h"
#include "wire.h"
#include <string.h>
static int read_port(void *ctx) { return getc(((Remote *)ctx)->in); }
static int write_port(int c, void *ctx) {
  return putc(c, ((Remote *)ctx)->out);
}
static int flush_port(void *ctx) { return fflush(((Remote *)ctx)->out); }

/* Check every remote range before using it as a host index. */
static int update(Remote *r, CvmState *state, Word *steps) {
  CvmLink *l = &r->link;
  CvmState s = *state;
  Cvm *vm = s.vm;
  Word i, n, addr, live, status, entering, executed;
  int c;
  for (;;) {
    c = receive(l);
    if (c == 'S')
      break;
    if (c == 'O') {
      c = receive(l);
      if (c < 0 || !vm->output || vm->output(c, vm->context) < 0)
        return 0;
    } else if (c == 'I') {
      fflush(stdout);
      c = vm->input ? vm->input(vm->context) : -1;
      send_word(l, (Word)c);
      flush_link(l);
    } else if (c == 'M') {
      addr = receive_word(l);
      n = receive_word(l);
      if (!addr || addr >= vm->memory_size || n > vm->memory_size - addr)
        return 0;
      for (i = 0; i < n && !l->failed; i++)
        vm->memory[addr + i] = (unsigned char)receive(l);
    } else
      return 0;
  }
  executed = receive_word(l);
  status = receive_word(l);
  s.pc = receive_word(l);
  s.base = receive_word(l);
  s.count = receive_word(l);
  s.sp = receive_word(l);
  s.depth = receive_word(l);
  s.nargs = receive_word(l);
  entering = receive_word(l);
  vm->result = receive_word(l);
  if (l->failed || executed > *steps || (*steps && !executed) ||
      status > CVM_TRAPPED || s.base > vm->register_count ||
      s.count > vm->register_count - s.base || s.sp > vm->memory_size ||
      s.depth > vm->frame_count || entering > 1 ||
      (!entering && s.nargs > vm->register_count - s.base - s.count) ||
      (entering && s.nargs > s.count))
    return 0;
  s.entering = (int)entering;
  s.status = (CvmStatus)status;
  for (i = 0; i < sizeof r->error; i++) {
    c = receive(l);
    if (c < 0 || (c && (c < 32 || c > 126)))
      return 0;
    r->error[i] = (char)c;
    if (!c)
      break;
  }
  if (i == sizeof r->error)
    return 0;
  s.error = status == CVM_TRAPPED ? r->error : NULL;
  live = s.base + s.count + (s.entering ? 0 : s.nargs);
  for (i = 0; i < live; i++)
    vm->regs[i] = receive_word(l);
  for (i = 0; i < s.depth; i++) {
    Frame *f = vm->frames + i;
    f->pc = receive_word(l);
    f->base = receive_word(l);
    f->count = receive_word(l);
    f->sp = receive_word(l);
    f->dest = receive_word(l);
    if (!f->pc || f->pc > s.size || f->base > vm->register_count ||
        f->count > vm->register_count - f->base || f->sp > vm->memory_size)
      return 0;
  }
  if (l->failed)
    return 0;
  *state = s;
  *steps = executed;
  return 1;
}
int remote_run(Remote *r, CvmState *s, Word *steps, const Word *points,
               Word count) {
  CvmLink *l = &r->link;
  Word i;
  if (!*steps)
    send_byte(l, 'R');
  else {
    send_byte(l, 'C');
    send_word(l, *steps);
    send_word(l, count);
    for (i = 0; i < count; i++)
      send_word(l, points[i]);
  }
  flush_link(l);
  return update(r, s, steps);
}
int remote_write(Remote *r, Cvm *vm, Word offset, Word size) {
  Word i;
  CvmLink *l = &r->link;
  send_byte(l, 'W');
  send_word(l, offset);
  send_word(l, size);
  for (i = 0; i < size; i++)
    send_byte(l, vm->memory[offset + i]);
  flush_link(l);
  return receive(l) == 'K';
}
int remote_open(Remote *r, const char *tx, const char *rx, CvmState *s,
                const unsigned char *image, size_t length) {
  CvmLink *l = &r->link;
  Word ram, regs, frames, steps = 0;
  r->out = fopen(tx, "ab");
  if (!r->out) {
    perror(tx);
    return 0;
  }
  r->in = fopen(rx, "rb");
  if (!r->in) {
    perror(rx);
    return 0;
  }
  l->context = r;
  l->read = read_port;
  l->write = write_port;
  l->flush = flush_port;
  if (receive_word(l) != WIRE_VERSION ||
      receive_word(l) != cvm_checksum(image, length)) {
    fputs("remote image or protocol mismatch\n", stderr);
    return 0;
  }
  ram = receive_word(l);
  regs = receive_word(l);
  frames = receive_word(l);
  if (!ram || ram > s->vm->memory_size || !regs ||
      regs > s->vm->register_count || frames > s->vm->frame_count ||
      s->sp > ram)
    return 0;
  s->vm->memory_size = ram;
  s->vm->register_count = regs;
  s->vm->frame_count = frames;
  return remote_run(r, s, &steps, NULL, 0);
}
void remote_close(Remote *r) {
  if (r->in) {
    send_byte(&r->link, 'Q');
    flush_link(&r->link);
    fclose(r->in);
  }
  if (r->out)
    fclose(r->out);
}
