#if defined(__unix__) || defined(__APPLE__)
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/stat.h>
#include <unistd.h>
#define HAS_POLL 1
#endif
#include "remote.h"
#include "wire.h"
#include <string.h>
#ifdef HAS_POLL
/** Bound idle time on either stream. A partial reply cannot be replayed. */
static int ready(int fd, short events, int ms) {
  struct pollfd p;
  int result;
  p.fd = fd;
  p.events = events;
  do {
    result = poll(&p, 1, ms);
  } while (result < 0 && errno == EINTR);
  if (!result)
    fputs("remote timeout\n", stderr);
  return result > 0 && (p.revents & events);
}
static int read_port(void *ctx) {
  Remote *r = ctx;
  int fd = fileno(r->in);
  if (r->index == r->length) {
    ssize_t n;
    do {
      if (!ready(fd, POLLIN, r->timeout))
        return -1;
      n = read(fd, r->buffer, sizeof r->buffer);
    } while (n < 0 && (errno == EINTR || errno == EAGAIN));
    if (n <= 0)
      return -1;
    r->length = (size_t)n;
    r->index = 0;
  }
  return r->buffer[r->index++];
}
static int write_port(int c, void *ctx) {
  Remote *r = ctx;
  int fd = fileno(r->out);
  unsigned char byte = (unsigned char)c;
  ssize_t n;
  do {
    n = write(fd, &byte, 1);
    if (n == 1)
      return c;
    if (n < 0 && errno == EINTR)
      continue;
    if (n >= 0 || errno != EAGAIN || !ready(fd, POLLOUT, r->timeout))
      return -1;
  } while (1);
}
static int flush_port(void *ctx) {
  (void)ctx;
  return 0;
}
static FILE *channel(const char *path, int output, int timeout) {
  int fd;
  FILE *f;
  for (;;) {
    fd = open(path, O_NONBLOCK | (output ? O_WRONLY : O_RDONLY));
    if (fd >= 0)
      break;
    if (errno != ENXIO)
      return NULL;
    if (timeout <= 0) {
      errno = ETIMEDOUT;
      return NULL;
    }
    poll(NULL, 0, timeout < 10 ? timeout : 10);
    timeout -= 10;
  }
  if (output) {
    struct stat info;
    if (fstat(fd, &info) || S_ISREG(info.st_mode)) {
      close(fd);
      errno = EINVAL;
      return NULL;
    }
  }
  f = fdopen(fd, output ? "wb" : "rb");
  if (!f)
    close(fd);
  return f;
}
#else
static int read_port(void *ctx) { return getc(((Remote *)ctx)->in); }
static int write_port(int c, void *ctx) {
  return putc(c, ((Remote *)ctx)->out);
}
static int flush_port(void *ctx) { return fflush(((Remote *)ctx)->out); }

#endif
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
    if (c == 'D' && r->studio)
      continue; /* USB delay heartbeat */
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
      status > CVM_TRAPPED ||
      (status == CVM_READY && (!s.pc || s.pc >= s.size)) ||
      s.base > vm->register_count || s.count > vm->register_count - s.base ||
      s.sp > vm->memory_size || s.depth > vm->frame_count || entering > 1 ||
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
/* Studio owns the serial handle on all hosts. Only the local process pipes
   use hex lines. Guest stdout and ordinary debugger commands stay separate. */
static int studio_read(void *ctx) {
  Remote *r = ctx;
  if (r->index == r->length) {
    static const char hex[] = "0123456789abcdef";
    char line[1027];
    size_t i, n;
    fputs("\036usb-read\n", stderr);
    fflush(stderr);
    if (!fgets(line, sizeof line, stdin))
      return -1;
    n = strcspn(line, "\r\n");
    if (!n || n > 1024 || n % 2 || !line[n])
      return -1;
    for (i = 0; i < n; i += 2) {
      const char *hi = strchr(hex, line[i]);
      const char *lo = strchr(hex, line[i + 1]);
      if (!hi || !lo)
        return -1;
      r->buffer[i / 2] = (unsigned char)((hi - hex) * 16 + (lo - hex));
    }
    r->index = 0;
    r->length = n / 2;
  }
  return r->buffer[r->index++];
}
static int studio_write(int c, void *ctx) {
  Remote *r = ctx;
  if (r->queued == sizeof r->outgoing)
    return -1;
  r->outgoing[r->queued++] = (unsigned char)c;
  return c;
}
static int studio_flush(void *ctx) {
  Remote *r = ctx;
  size_t i;
  fputs("\036usb-write ", stderr);
  for (i = 0; i < r->queued; i++)
    fprintf(stderr, "%02x", (unsigned)r->outgoing[i]);
  r->queued = 0;
  fputc('\n', stderr);
  return fflush(stderr);
}

static int handshake(Remote *r, CvmState *s, const unsigned char *image,
                     size_t length) {
  CvmLink *l = &r->link;
  Word ram, regs, frames, steps = 0;
  if (receive_word(l) != WIRE_VERSION ||
      receive_word(l) != cvm_checksum(image, length)) {
    fputs("remote image or protocol mismatch\n", stderr);
    return 0;
  }
  ram = receive_word(l);
  regs = receive_word(l);
  frames = receive_word(l);
  if (l->failed || !ram || ram > s->vm->memory_size || !regs ||
      regs > s->vm->register_count || frames > s->vm->frame_count ||
      s->sp > ram)
    return 0;
  s->vm->memory_size = ram;
  s->vm->register_count = regs;
  s->vm->frame_count = frames;
  return remote_run(r, s, &steps, NULL, 0);
}
int remote_open(Remote *r, const char *tx, const char *rx, CvmState *s,
                const unsigned char *image, size_t length) {
  CvmLink *l = &r->link;
  if (r->studio) {
    r->in = stdin;
    l->context = r;
    l->read = studio_read;
    l->write = studio_write;
    l->flush = studio_flush;
    return handshake(r, s, image, length);
  }
#ifdef HAS_POLL
  if (!r->timeout)
    r->timeout = 5000;
  r->out = channel(tx, 1, r->timeout);
#else
  if (r->timeout) {
    fputs("remote timeouts require poll support\n", stderr);
    return 0;
  }
  r->out = fopen(tx, "r+b");
#endif
  if (!r->out) {
    perror(tx);
    return 0;
  }
#ifdef HAS_POLL
  r->in = channel(rx, 0, r->timeout);
#else
  r->in = fopen(rx, "rb");
#endif
  if (!r->in) {
    perror(rx);
    return 0;
  }
  l->context = r;
  l->read = read_port;
  l->write = write_port;
  l->flush = flush_port;
  return handshake(r, s, image, length);
}
void remote_close(Remote *r) {
  if (r->studio)
    return; /* Studio also sends Q when Stop terminates this process. */
  if (r->in) {
    send_byte(&r->link, 'Q');
    flush_link(&r->link);
    fclose(r->in);
  }
  if (r->out)
    fclose(r->out);
}
