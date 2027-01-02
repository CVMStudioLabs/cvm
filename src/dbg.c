/* Hosted instruction debugger. Guest output owns stdout. */
#include "tool_version.h"
#include "debug.h"
#include "debugger/expr.h"
#include "debugger/remote.h"
#include "debugger/screen.h"
#include "debugger/source.h"
#include "debugger/values.h"
#include "isa.h"
#include "names.h"
#include "sim.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define U(x) ((unsigned long)(x))
#define EQ(a, b) (strcmp((a), (b)) == 0)
#define LIMIT 10000000UL
#ifndef CVM_FRAMES
#define CVM_FRAMES 1024
#endif

static unsigned char memory[MEMORY];
static Word regs[MAX_REGS];
static Frame frames[CVM_FRAMES];
static Cvm vm = {memory,     MEMORY, regs, MAX_REGS, frames,
                 CVM_FRAMES, NULL,   NULL, NULL,     0};
static unsigned char *image, *breaks;
static size_t length;
static CvmState state;
static Remote remote;
static int disconnected;
static Word selected;
static View view(void) {
  View v;
  v.state = &state;
  v.frame = selected;
  v.pc = selected ? frames[state.depth - selected].pc - 1 : state.pc;
  v.sp = selected ? frames[state.depth - selected].sp : state.sp;
  return v;
}
static volatile sig_atomic_t interrupted;
static void interrupt_guest(int sig) {
  (void)sig;
  interrupted = 1;
}
static Sim sim;
static const CvmHost *host;
static void simulator_panel(Screen *screen) {
  char line[160];
  Word address;
  screen_note(screen, "");
  sprintf(line, "%s  %lu ms", sim.profile->name, U(sim.millis));
  screen_note(screen, line);
  sprintf(line, "Events %lu  Frames %lu/%lu", U(sim.events.count),
          U(state.depth), U(vm.frame_count));
  screen_note(screen, line);
  for (address = 8; address <= 0x77; address++) {
    const CvmSimDevice *d = cvm_sim_find(&sim.bus, address);
    const CvmSimOptions *options = &sim.bus.options[address];
    CvmSimControl c;
    unsigned i;
    if (!d)
      continue;
    sprintf(line, "%02lx %.48s%s", U(address), d->name,
            options->offline   ? " offline"
            : options->timeout ? " timeout"
                               : "");
    screen_note(screen, line);
    for (i = 2; !cvm_sim_control(&sim.bus, address, i, &c); i++) {
      sprintf(line, " %.32s %d %.16s", c.name, c.value, c.unit);
      screen_note(screen, line);
    }
  }
}
static void panel(int ansi) {
  static Screen screen;
  View v = view();
  screen_build(&screen, &v, ansi, breaks,
               state.status == CVM_TRAPPED  ? "trapped"
               : state.status == CVM_HALTED ? "halted"
                                            : "paused");
  if (sim.profile)
    simulator_panel(&screen);
  screen_render(&screen, stderr, ansi);
}

typedef struct {
  Word pc, hits;
  int enabled, temporary;
  char condition[256];
} Breakpoint;
static Breakpoint points[256];
static int check_break(void) {
  unsigned id;
  Breakpoint *point;
  if (state.pc >= state.size || !(id = breaks[state.pc]))
    return 0;
  point = points + id;
  if (!point->enabled)
    return 0;
  if (point->condition[0]) {
    View v = view();
    DValue result;
    if (!evaluate(&v, point->condition, 0, &result) ||
        (result.type->kind != 'i' && result.type->kind != 'p')) {
      fprintf(stderr, "cannot evaluate breakpoint %u condition\n", id);
      return 1;
    }
    if (!result.value)
      return 0;
  }
  ++point->hits;
  fprintf(stderr, "breakpoint at pc %lu (#%u hit %lu)\n", U(state.pc), id,
          U(point->hits));
  if (point->temporary)
    breaks[state.pc] = 0;
  return 1;
}

#define WATCHES 16
typedef struct {
  Word start, size, offset, length;
  char mode;
  int event, filter_kind, filter_source;
  Word kind, source, depth, end;
  unsigned char *before;
} Watch;
static Watch watches[WATCHES];
static int watch_count;
static void unwatch(unsigned slot) {
  free(watches[slot].before);
  memset(watches + slot, 0, sizeof *watches);
  while (watch_count && !watches[watch_count - 1].size &&
         !watches[watch_count - 1].event)
    --watch_count;
}
static int watch_ram(Word address, Word size, char mode, int append, Word end) {
  unsigned char *buf;
  int slot = 0;
  if (!size || address >= vm.memory_size || size > vm.memory_size - address)
    return -1;
  if (append)
    for (slot = 1; slot < WATCHES && watches[slot].size; ++slot) {
    }
  if (slot == WATCHES)
    return -1;
  buf = malloc(size);
  if (!buf)
    return -1;
  unwatch(slot);
  watches[slot].start = address;
  watches[slot].size = size;
  watches[slot].mode = mode;
  watches[slot].depth = state.depth - selected;
  watches[slot].end = end;
  watches[slot].before = buf;
  if (watch_count <= slot)
    watch_count = slot + 1;
  fprintf(stderr, "watching data %lu length %lu (#%d %c)\n", U(address),
          U(size), slot + 1, mode);
  return 0;
}

static void show_reg(Word n, Word value) {
  fprintf(stderr, "r%lu = 0x%08lx (", U(n), U(value));
  if (value & 0x80000000UL)
    fprintf(stderr, "-%lu", U(0u - value));
  else
    fprintf(stderr, "%lu", U(value));
  fprintf(stderr, ")\n");
}

/* Bits 0..2 indicate which of A, B and C are read as registers. */
static int sources(Word op) {
  if (op >= ADD && op <= SLE)
    return 6;
  if (op >= ADDI && op <= SLEI)
    return 2;
  switch (op) {
  case JNZ:
  case JZ:
  case BGEI:
  case BGEUI:
  case PUSH:
  case RET:
    return 1;
  case MOV:
  case LOAD:
  case CALL:
  case OUT:
  case PUTS:
    return 2;
  case STORE:
    return 3;
  case CALL1:
    return 4;
  case COPY:
  case FILL:
    return 7;
  default:
    return 0;
  }
}

static void disasm(Word pc, int operands) {
  CvmInstruction ins;
  const char *err = cvm_decode(&state, pc, &ins);
  Word r[3];
  int i, mask;
  fprintf(stderr, "%s pc %lu  ", pc == state.pc ? "->" : "  ", U(pc));
  if (err) {
    fprintf(stderr, "%s\n", err);
    return;
  }
  fprintf(stderr, "%s %lu %lu %lu\n",
          ins.op <= LAST_OPCODE ? opcode_names[ins.op] : "UNKNOWN", U(ins.a),
          U(ins.b), U(ins.c));
  if (!operands)
    return;
  r[0] = ins.a;
  r[1] = ins.b;
  r[2] = ins.c;
  mask = sources(ins.op);
  for (i = 0; i < 3; i++)
    if ((mask & (1 << i)) && r[i] < state.count)
      show_reg(r[i], regs[state.base + r[i]]);
}

static void backtrace(void);
static void where(void) {
  if (state.status == CVM_TRAPPED)
    fprintf(stderr, "trap at pc %lu: %s\n", U(state.pc), state.error);
  if (state.status == CVM_HALTED)
    fprintf(stderr, "halted result %lu (0x%08lx)\n", U(vm.result),
            U(vm.result));
  source_show(state.pc);
  disasm(state.pc, 1);
  if (locations && state.status == CVM_TRAPPED)
    backtrace();
}

static void backtrace(void) {
  Word i;
  fprintf(stderr, "#0 pc %lu\n", U(state.pc));
  source_show(state.pc);
  for (i = 0; i < state.depth; i++) {
    Word pc = frames[state.depth - 1 - i].pc - 1;
    fprintf(stderr, "#%lu caller pc %lu\n", U(i + 1), U(pc));
    source_show(pc);
  }
}

/* Intersect the pending write with the watch range. Both ends are
   validated before addition, even when inspecting a faulting program. */
static Word snapshot(Watch *w, const CvmInstruction *ins, Word *start) {
  Word *r = regs + state.base, addr, n, end;
  if (!state.entering && ins->op == NATIVE && ins->c == 4 && state.nargs == 4 &&
      ins->b == (Word)(w->mode == 'r' ? CVM_I2C_SEND : CVM_I2C_RECEIVE)) {
    addr = r[state.count + 2];
    n = r[state.count + 3];
    if (!addr || n > CVM_I2C_MAX)
      return 0;
  } else if (w->mode == 'r') {
    if (ins->b >= state.count)
      return 0;
    addr = r[ins->b];
    if (ins->op == LOAD)
      n = ins->c;
    else if (ins->op == COPY && ins->c < state.count)
      n = r[ins->c];
    else if (ins->op == PUTS && addr < MEMORY) {
      n = 0;
      while (n < MEMORY - addr && memory[addr + n])
        ++n;
      if (n < MEMORY - addr)
        ++n;
    } else
      return 0;
  } else if ((sim.profile || remote.in) && ins->op == NATIVE &&
             ins->b == CVM_EVENT_POLL && ins->c == 1 && state.nargs == 1) {
    addr = r[state.count];
    n = CVM_EVENT_BYTES;
  } else if (ins->a >= state.count || ins->b >= state.count)
    return 0;
  else if (ins->op == STORE) {
    addr = r[ins->b];
    n = ins->c;
  } else if ((ins->op == COPY || ins->op == FILL) && ins->c < state.count) {
    addr = r[ins->a];
    n = r[ins->c];
  } else
    return 0;
  if (addr >= MEMORY || n > MEMORY - addr)
    return 0;
  *start = addr > w->start ? addr : w->start;
  end = addr + n;
  if (end > w->start + w->size)
    end = w->start + w->size;
  if (end <= *start)
    return 0;
  memcpy(w->before, memory + *start, end - *start);
  return end - *start;
}

static void show_event(const CvmEvent *event) {
  fprintf(stderr, "kind %lu source %lu value %lu timestamp_ms %lu\n",
          U(event->kind), U(event->source), U(event->value),
          U(event->timestamp_ms));
}

static void show_events(void) {
  CvmEvent records[SIM_EVENT_CAPACITY];
  Word lost;
  size_t i, count = cvm_events_snapshot(&sim.events, &lost, records,
                                        SIM_EVENT_CAPACITY);
  fprintf(stderr, "events pending %lu lost %lu\n", U(count), U(lost));
  for (i = 0; i < count && i < SIM_EVENT_CAPACITY; ++i) {
    if (i)
      fprintf(stderr, "event %lu ", U(i + 1));
    else
      fputs("oldest ", stderr);
    show_event(&records[i]);
  }
}

/* Inspect simulator latches only. Device callbacks may consume input. */
static void show_controls(void) {
  Word address;
  for (address = 8; address <= 0x77; address++) {
    unsigned i;
    CvmSimControl c;
    for (i = 0; !cvm_sim_control(&sim.bus, address, i, &c); i++)
      fprintf(stderr, "0x%02lx %s %d %s [%d,%d]\n", U(address), c.name, c.value,
              c.unit, c.minimum, c.maximum);
  }
}
static void show_devices(void) {
  Word i;
  fprintf(stderr, "board %s LED %s button %s\n", sim.profile->name,
          sim.profile->led, sim.profile->button);
  fprintf(stderr, "GPIO_INPUT 0x%08lx GPIO_OUTPUT 0x%08lx millis %lu\n",
          U(sim.input), U(sim.output), U(sim.millis));
  for (i = 8; i <= 0x77; ++i) {
    const CvmSimDevice *device = cvm_sim_find(&sim.bus, i);
    if (!device)
      continue;
    fprintf(stderr, "I2C 0x%02lx %s", U(i), device->name);
    if (device == &sim.sensor.device)
      fprintf(stderr, " %d C", sim.sensor.celsius);
    fputc('\n', stderr);
  }
  for (i = 0; i < sim.board.count; ++i) {
    const CvmPin *pin = &sim.board.pins[i];
    Word bits = pin->service == CVM_GPIO_GET ? sim.input : sim.output;
    int high = (bits & ((Word)1 << pin->line)) != 0;
    int active = pin->active_low ? !high : high;
    if (pin->device == CVM_LED_USER && pin->service == CVM_GPIO_TOGGLE)
      fprintf(stderr, "%s LED %s\n", sim.profile->color, active ? "on" : "off");
    else if (pin->device == CVM_BUTTON_USER)
      fprintf(stderr, "user button %s\n", active ? "pressed" : "released");
  }
}

enum Mode { STEP, NEXT, RUN, LINE, OVER, FINISH, UNTIL };
static Word until_pc;
static int mapped(Word pc) {
  return locations && pc < state.size && locations[pc].file;
}
static int changed_line(Word before, Word after) {
  return !mapped(after) || locations[before].line != locations[after].line ||
         locations[before].unit != locations[after].unit ||
         strcmp(locations[before].file, locations[after].file);
}
static void expire_watches(int restarting) {
  int i;
  for (i = 0; i < watch_count; i++) {
    Watch *w = watches + i;
    if (w->end &&
        (restarting || state.status == CVM_HALTED || state.depth < w->depth ||
         (state.depth == w->depth && state.pc >= w->end))) {
      fprintf(stderr, "watch #%d left scope\n", i + 1);
      unwatch(i);
    }
  }
}
static void resume(enum Mode mode, Word limit) {
  Word origin = state.pc, depth = state.depth, target = state.pc + 1;
  CvmInstruction ins;
  selected = 0;
  if ((mode == LINE || mode == OVER) && !mapped(origin))
    mode = mode == LINE ? STEP : NEXT;
  if (mode == NEXT && state.status == CVM_READY &&
      (cvm_decode(&state, state.pc, &ins) ||
       (ins.op != CALL && ins.op != CALLD && ins.op != CALL1)))
    mode = STEP;
  while (state.status == CVM_READY) {
    Word transfer_start = 0;
    Word pc = state.pc, previous = sim.output, writes = sim.writes;
    int slot, stop = 0, match = 0;
    Watch *primary = watches;
    CvmEvent pending;
    if (interrupted) {
      interrupted = 0;
      fputs("execution interrupted\n", stderr);
      break;
    }
    if (watch_count && !cvm_decode(&state, pc, &ins)) {
      if (!state.entering && ins.op == NATIVE && state.nargs == 4 && ins.c == 4)
        transfer_start = regs[state.base + state.count + 2];
      for (slot = 0; slot < watch_count; slot++) {
        Watch *w = watches + slot;
        w->length =
            w->size && w->start < MEMORY ? snapshot(w, &ins, &w->offset) : 0;
      }
      if (primary->event && ins.op == NATIVE && ins.b == CVM_EVENT_POLL &&
          cvm_events_inspect(&sim.events, NULL, &pending))
        match = (!primary->filter_kind || primary->kind == pending.kind) &&
                (!primary->filter_source || primary->source == pending.source);
    }
    if (remote.in) {
      Word stop_pc[AGENT_STOPS], count = 0, steps = 1, id;
      /* Batching is safe only when host-side instruction observation is
         unnecessary. All stop conditions are evaluated on the host. */
      if (mode == RUN && !watch_count) {
        steps = limit < BATCH ? limit : BATCH;
        for (id = 1; id < 256; id++)
          if (breaks[points[id].pc] == id && points[id].enabled) {
            if (count == AGENT_STOPS) {
              steps = 1;
              count = 0;
              break;
            }
            stop_pc[count++] = points[id].pc;
          }
      }
      if (!remote_run(&remote, &state, &steps, stop_pc, count)) {
        disconnected = 1;
        return;
      }
      limit -= steps - 1;
      if (state.status != CVM_READY)
        break;
    } else if (cvm_step(&state) != CVM_READY)
      break;
    if (match && regs[state.base + ins.a]) {
      fprintf(stderr, "delivered at pc %lu ", U(pc));
      show_event(&pending);
      stop = 1;
    }
    if (primary->size && primary->start == CVM_GPIO_OUTPUT &&
        writes != sim.writes) {
      fprintf(stderr, "write at pc %lu GPIO_OUTPUT: 0x%08lx -> 0x%08lx\n",
              U(pc), U(previous), U(sim.output));
      stop = 1;
    }
    for (slot = 0; slot < watch_count; slot++) {
      Watch *w = watches + slot;
      Word i, start = w->offset, n = w->length;
      if (n && ins.op == NATIVE &&
          (ins.b == CVM_I2C_RECEIVE || ins.b == CVM_I2C_SEND)) {
        Word done = regs[state.base + ins.a] >> 8;
        Word skip = start - transfer_start;
        if (skip >= done)
          continue;
        if (n > done - skip)
          n = done - skip;
      }
      if (!n || (ins.op == NATIVE && !regs[state.base + ins.a]))
        continue;
      for (i = 0; i < n && w->before[i] == memory[start + i]; ++i) {
      }
      if (w->mode == 'c' && i == n)
        continue;
      fprintf(stderr, "%s at pc %lu data %lu length %lu (#%d)\n",
              w->mode == 'r' ? "read" : "write", U(pc), U(start), U(n),
              slot + 1);
      if (w->mode != 'r') {
        if (i == n)
          fprintf(stderr, "bytes unchanged\n");
        else
          fprintf(stderr, "data %lu: %02x -> %02x\n", U(start + i),
                  (unsigned)w->before[i], (unsigned)memory[start + i]);
      }
      stop = 1;
    }
    expire_watches(0);
    /* A data stop can coincide with entry to a code breakpoint. Account
       for both before resuming past this PC, including one-shot stops. */
    if (check_break() || stop || mode == STEP)
      break;
    if (mode == NEXT && state.pc == target && state.depth == depth)
      break;
    if ((mode == FINISH && state.depth < depth) ||
        (mode == UNTIL && state.pc == until_pc && state.depth <= depth))
      break;
    if ((mode == LINE || (mode == OVER && state.depth <= depth)) &&
        (state.depth != depth || changed_line(origin, state.pc) ||
         state.pc <= origin))
      break;
    if (!--limit) {
      fprintf(stderr, "instruction limit reached\n");
      break;
    }
  }
  expire_watches(0);
  fflush(stdout);
  where();
}

static int number(const char *s, Word *x) {
  char *end;
  unsigned long v;
  if (!s || *s == '-')
    return 0;
  errno = 0;
  v = strtoul(s, &end, 0);
  if (errno || end == s || *end || v > 4294967295UL)
    return 0;
  *x = (Word)v;
  return 1;
}

/** Reset queued bytes and EOF on each new debugger run. */
static struct {
  unsigned char bytes[256];
  unsigned int at, length;
  int ended;
} answers;
#include "debugger/commands.h"

static void usage(void) {
  fputs("usage: cvmdbg [--files] [--target vm|sim|sim-f446re|sim-pico2|sim-feather|sim-esp32p4] "
        "[--tmp102 C] [--emc2101 C] [--ssd1306[=0x3c|0x3d]] [--replay FILE] [--console "
        "stdio|uart] [-x commands] "
        "[--input bytes] [--tui|--studio] [--remote TX RX [--timeout MS]] "
        "file.cvm\n",
        stderr);
}
static int load(const char *path) {
  FILE *f = fopen(path, "rb");
  long n;
  if (!f) {
    perror(path);
    return 0;
  }
  if (fseek(f, 0, SEEK_END) || (n = ftell(f)) < 16 ||
      (unsigned long)n > 20UL + MEMORY + 16UL * MAX_CODE ||
      fseek(f, 0, SEEK_SET)) {
    fclose(f);
    fprintf(stderr, "invalid image size\n");
    return 0;
  }
  length = (size_t)n;
  image = malloc(length);
  if (!image || fread(image, 1, length, f) != length) {
    fclose(f);
    fprintf(stderr, "cannot load image\n");
    return 0;
  }
  fclose(f);
  if (cvm_start_host(&state, &vm, image, length, host) == CVM_TRAPPED) {
    fprintf(stderr, "%s\n", state.error);
    return 0;
  }
  source_load(path, image, length, state.size);
  breaks = calloc(state.size ? state.size : 1, 1);
  if (!breaks)
    fprintf(stderr, "cannot allocate breakpoints\n");
  return breaks != NULL;
}

/* Studio reads record-prefixed lines on stderr. Guest bytes stay on stdout. */
static void studio_local(void *context, const char *text) {
  (void)context;
  fprintf(stderr, "\036local %s\n", text);
}

/* Display-only expressions are distinct from write watchpoints. */
static char probes[16][256];
static int probe_bits[16];
static unsigned probe_count;

/* A negative scale selects the normal expression display. */
static int observe(char *line) {
  int bits = -1;
  char *expr = line + 8;
  if (probe_count == 16)
    return -1;
  line[strcspn(line, "\r\n")] = 0;
  if (line[7] == 'q') {
    Word q;
    expr = strchr(line + 9, ' ');
    if (!expr)
      return -1;
    *expr++ = 0;
    if (!number(line + 9, &q) || q > 31)
      return -1;
    bits = (int)q;
  }
  if (!*expr)
    return -1;
  probe_bits[probe_count] = bits;
  strcpy(probes[probe_count++], expr);
  return 0;
}

/** Read a typed graphics canvas from the existing VM memory mirror.
 * value_lookup checks each object's full span before exposing an address.
 * A panel snapshot is independent of this untransferred guest data. */
static void studio_canvas(View *v) {
  DValue canvas, dirty, initialized;
  unsigned i;
  if (!locations || !value_lookup(v, "cvm_gfx_canvas", &canvas) ||
      canvas.type->kind != 'a' || canvas.type->size != 1024 ||
      !value_lookup(v, "cvm_gfx_ready", &initialized) || !initialized.value ||
      !value_lookup(v, "cvm_gfx_dirty", &dirty))
    return;
  fprintf(stderr, "\036canvas %lu ", U(dirty.value & 255));
  for (i = 0; i < 1024; ++i)
    fprintf(stderr, "%02x", (unsigned)vm.memory[canvas.address + i]);
  fputc('\n', stderr);
}

static void studio_snapshot(void) {
  View v = view();
  Location *l = locations && v.pc < state.size ? &locations[v.pc] : NULL;
  unsigned x;
  fflush(stdout);
  fprintf(stderr, "\036at %lu %lu %s\n", U(v.pc), l ? U(l->line) : 0UL,
          l && l->file ? l->file : "");
  if (l && l->file && state.status == CVM_READY)
    values_preview(&v, studio_local, NULL);
  for (x = 0; x <= state.depth; x++) {
    Word pc = x ? frames[state.depth - x].pc - 1 : state.pc;
    Location *site = locations && pc < state.size ? &locations[pc] : NULL;
    fprintf(stderr, "\036frame %c #%u pc %lu %s %s:%lu\n",
            x == selected ? '*' : ' ', x, U(pc),
            site && site->function ? site->function : "?",
            site && site->file ? site->file : "?", site ? U(site->line) : 0UL);
  }
  for (x = 1; x < 256; x++) {
    Breakpoint *p = points + x;
    if (p->pc < state.size && breaks[p->pc] == x)
      fprintf(stderr, "\036point #%u %s pc %lu hits %lu %s\n", x,
              p->enabled ? "enabled" : "disabled", U(p->pc), U(p->hits),
              p->condition);
  }
  for (x = 0; x < probe_count; x++) {
    DValue result;
    int ok = state.status == CVM_READY && evaluate(&v, probes[x], 0, &result);
    fprintf(stderr, "\036probe %s = ", probes[x]);
    if (ok && probe_bits[x] >= 0 && result.type->kind == 'i')
      show_fixed(result.value, probe_bits[x]);
    else if (ok && probe_bits[x] < 0)
      value_show(&v, result);
    else
      fputs("<unavailable> (check scope, type, index or divisor)", stderr);
    fputc('\n', stderr);
  }
  studio_canvas(&v);
  sim_snapshot(&sim, stderr);
  if (state.status == CVM_HALTED)
    fprintf(stderr, "\036result %lu\n", U(vm.result));
  fprintf(stderr, "\036ready %s\n", state.status == CVM_READY ? "paused" :
          state.status == CVM_HALTED ? "halted" : "trapped");
  fflush(stderr);
}

/** Receive only explicitly requested, hex-framed guest input. Commands
 * remain on the ordinary debugger stream while the guest is paused. */
static int studio_input(void *context) {
  char reply[520];
  unsigned int i, value;
  size_t n;
  (void)context;
  if (answers.ended)
    return EOF;
  if (answers.at < answers.length)
    return answers.bytes[answers.at++];
  fflush(stdout);
  fputs("\036guest-input line\n", stderr);
  fflush(stderr);
  answers.ended = 1;
  if (!fgets(reply, sizeof reply, stdin) || reply[0] != ':')
    return EOF;
  n = strcspn(reply + 1, "\r\n");
  if (!n || n > 512 || n % 2)
    return EOF;
  for (i = 0; i < n / 2; ++i) {
    if (sscanf(reply + 1 + 2 * i, "%2x", &value) != 1)
      return EOF;
    answers.bytes[i] = (unsigned char)value;
  }
  answers.ended = 0;
  answers.length = (unsigned int)n / 2;
  answers.at = 1;
  return answers.bytes[0];
}

int main(int argc, char **argv) {
  char line[256];
  HostOptions options = {0};
  FILE *commands = stdin, *guest = NULL;
  const char *script = NULL, *data = NULL, *tx = NULL, *rx = NULL;
  int i, rc = 0, tui = 0, studio = 0, live_input = 0, active = 0;
  if (version_requested(argc, argv))
    return 0;
  if (argc == 2 && EQ(argv[1], "--help")) {
    usage();
    help();
    return 0;
  }
  for (i = 1; i < argc - 1; i++) {
    if (EQ(argv[i], "--remote") && i + 2 < argc - 1 && !tx) {
      tx = argv[++i];
      rx = argv[++i];
    } else if (EQ(argv[i], "--timeout") && !remote.timeout) {
      Word ms;
      if (!number(argv[++i], &ms) || !ms || ms > 600000) {
        usage();
        return 2;
      }
      remote.timeout = (int)ms;
    } else if (EQ(argv[i], "--tui"))
      tui = 1;
    else if (EQ(argv[i], "--studio-usb"))
      remote.studio = 1;
    else if (EQ(argv[i], "--studio-input"))
      live_input = 1;
    else if (EQ(argv[i], "--studio"))
      studio = 1;
    else if (EQ(argv[i], "-x"))
      script = argv[++i];
    else if (EQ(argv[i], "--input"))
      data = argv[++i];
    else if (EQ(argv[i], "--ram") || EQ(argv[i], "--frames") ||
             EQ(argv[i], "--registers")) {
      Word limit;
      Word *field = EQ(argv[i], "--ram") ? &vm.memory_size :
                    EQ(argv[i], "--frames") ? &vm.frame_count : &vm.register_count;
      if (++i >= argc - 1 || !number(argv[i], &limit) || !limit || limit > *field) {
        fputs("invalid resource limit\n", stderr);
        return 2;
      }
      *field = limit;
    } else if (!host_option(argv, &i, &options)) {
      usage();
      return 2;
    }
  }
  if ((live_input && (!studio || remote.studio || data || options.profile)) ||
      (remote.studio && (!studio || options.profile || options.files || data)) ||
      (options.files && (options.profile || tx)) || (studio && (tui || script || tx)) || (!tx && remote.timeout) || (tx && options.profile) || i != argc - 1 ||
      argv[i][0] == '-' ||
      ((options.uart_console || options.with_sensor || options.with_tmp102 ||
        options.with_oled || options.trace) &&
       !options.profile)) {
    usage();
    return 2;
  }
  if (script && !(commands = fopen(script, "r"))) {
    perror(script);
    return 2;
  }
  if (data && !(guest = fopen(data, "rb"))) {
    perror(data);
    rc = 2;
    goto done;
  }
  host = hosted_init(&sim, &vm, &options,
                     guest    ? guest
                     : script ? stdin
                              : NULL);
  if (live_input)
    vm.input = studio_input;
  if (options.profile && !host) {
    fputs("invalid simulator board mapping\n", stderr);
    rc = 125;
    goto done;
  }
  if (!load(argv[i])) {
    rc = 125;
    goto done;
  }
  if (tx || remote.studio) {
#ifdef SIGPIPE
    signal(SIGPIPE, SIG_IGN);
#endif
    if (!remote_open(&remote, tx, rx, &state, image, length)) {
      fputs("remote connection failed\n", stderr);
      rc = 125;
      goto done;
    }
  }
  signal(SIGINT, interrupt_guest);
  if (tui) {
    fputs("\033[?1049h", stderr);
    active = 1;
    panel(1);
  }
  fprintf(stderr, "%lu instructions, type help for commands\n", U(state.size));
  where();
  /* Publish the validated map once. Paths are the final field and may
     contain spaces. Studio sends short numeric break commands in reply. */
  if (studio && sim.profile) {
    unsigned index;
    /* Export the parsed scenario once, independent of subsequent file edits. */
    for (index = 0; index < sim.changes; ++index) {
      const SimChange *change = &sim.trace[index];
      fprintf(stderr, "\036scenario %lu ", U(change->time));
      if (change->kind == INPUT_GPIO)
        fprintf(stderr, "gpio %lu\n", U(change->address));
      else if (change->kind == INPUT_EVENT)
        fprintf(stderr, "event %lu %lu %lu\n", U(change->event.kind),
                U(change->event.source), U(change->event.value));
      else
        fprintf(stderr, "0x%02lx %s %d\n", U(change->address), change->name,
                change->value);
    }
  }
  if (studio && locations) {
    Word pc;
    /* Prefer the repeated loop test over one-time FOR initialization. */
    for (pc = 1; pc < state.size; pc++) {
      CvmInstruction ins;
      Location *site;
      const char *ext;
      if (cvm_decode(&state, pc, &ins) || ins.op != JMP || ins.a >= pc)
        continue;
      site = locations + ins.a;
      ext = site->file ? strrchr(site->file, '.') : NULL;
      if (ext && !strcmp(ext, ".bas"))
        fprintf(stderr, "\036site %lu %lu %lu %s\n", U(ins.a), U(site->unit),
                U(site->line), site->file);
    }
    for (pc = 1; pc < state.size; pc++) {
      Location *site = locations + pc;
      if (site->file)
        fprintf(stderr, "\036site %lu %lu %lu %s\n", U(pc), U(site->unit),
                U(site->line), site->file);
    }
  }
  for (;;) {
    int action;
    char request[256];
    interrupted = 0;
    if (tui)
      panel(1);
    if (studio)
      studio_snapshot();
    else if (!script)
      fputs("cvmdbg> ", stderr);
    if (!fgets(line, sizeof line, commands)) {
      if (interrupted) {
        clearerr(commands);
        continue;
      }
      break;
    }
    strcpy(request, line);
    if (!strchr(line, '\n') && !feof(commands)) {
      int ch;
      do {
        ch = getc(commands);
      } while (ch != EOF && ch != '\n');
      action = -1;
    } else if (studio && (!strncmp(line, "observe ", 8) ||
                          !strncmp(line, "observeq ", 9))) {
      action = observe(line);
    } else if (studio && !strncmp(line, "unobserve\n", 10)) {
      probe_count = 0;
      action = 0;
    } else
      action = dispatch(line, studio ? request : NULL);
    if (studio && !action && sim.profile && *request) {
      request[strcspn(request, "\r\n")] = 0;
      fprintf(stderr, "\036applied %s\n", request);
    }
    if (disconnected) {
      fputs("lost remote connection or invalid reply\n", stderr);
      rc = 125;
      break;
    }
    if (action == 1)
      break;
    if (action < 0) {
      fputs("invalid command or range, type help\n", stderr);
      if (script) {
        rc = 2;
        break;
      }
    }
  }
  if (ferror(commands))
    rc = 2;
done:
  hosted_close(&sim);
  remote_close(&remote);
  if (active)
    fputs("\033[r\033[?1049l", stderr);
  if (commands != stdin)
    fclose(commands);
  if (guest)
    fclose(guest);
  source_free();
  free(breaks);
  while (watch_count)
    unwatch(watch_count - 1);
  free(image);
  return rc;
}
