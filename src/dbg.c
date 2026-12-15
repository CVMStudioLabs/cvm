/* Hosted instruction debugger. Guest output owns stdout. */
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
static void panel(int ansi) {
  Screen screen;
  screen_build(&screen, view().pc, selected, state.size, breaks,
               state.status == CVM_TRAPPED  ? "trapped"
               : state.status == CVM_HALTED ? "halted"
                                            : "paused");
  screen_render(&screen, stderr, ansi);
}
static Sim sim;
static const CvmHost *host;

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
  Word kind, source;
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
static int watch_ram(Word address, Word size, char mode, int append) {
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
  if (w->mode == 'r') {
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
  } else if (host && ins->op == NATIVE && ins->b == CVM_EVENT_POLL &&
             ins->c == 1 && state.nargs == 1) {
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
static void show_devices(void) {
  Word i;
  fprintf(stderr, "board %s LED %s button %s\n", sim.profile->name,
          sim.profile->led, sim.profile->button);
  fprintf(stderr, "GPIO_INPUT 0x%08lx GPIO_OUTPUT 0x%08lx millis %lu\n",
          U(sim.input), U(sim.output), U(sim.millis));
  for (i = 0; i < sim.board.count; ++i) {
    const CvmPin *pin = &sim.board.pins[i];
    Word bits = pin->service == CVM_GPIO_GET ? sim.input : sim.output;
    int high = (bits & ((Word)1 << pin->line)) != 0;
    int active = pin->active_low ? !high : high;
    if (pin->device == CVM_LED_GREEN)
      fprintf(stderr, "green LED %s\n", active ? "on" : "off");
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

static void help(void) {
  fputs("break|tbreak location [if condition] | info breakpoints | "
        "enable|disable ID\n"
        "watch|addwatch|rwatch|cwatch object | info watches | unwatch [ID]\n",
        stderr);
  fputs("run | screen | Ctrl-C to interrupt execution\n", stderr);
  fputs("frame [number] | up | down | args | locals | globals | print "
        "expression | set object = expression | "
        "ptype name\n",
        stderr);
  fputs("stepi (si) | nexti (ni) | finish | until line|location\n", stderr);
  fputs("list [location] | info functions | break/delete function|file:line\n",
        stderr);
  fputs("step (s) | next (n) [limit] | continue (c) [limit] | restart\n"
        "break PC | delete PC | disasm [PC [count]] | where | regs | bt\n"
        "mem offset count | watch offset count | unwatch | help | quit (q)\n"
        "sim only: devices | gpio mask | watch 0x40020014 4\n"
        "          event kind source value | events | advance ms\n"
        "          watch event [kind [source]] | i2c reg [count]\n",
        stderr);
}

/* Return 1 to exit, -1 for a command error, 0 to keep reading. */
static int command(char *line) {
  const char *sep = " \t\r\n";
  char *cmd = strtok(line, sep), *a, *b;
  Word x = state.pc, y = 1, i;
  if (!cmd || *cmd == '#')
    return 0;
  if (EQ(cmd, "print") || EQ(cmd, "p") || EQ(cmd, "ptype") || EQ(cmd, "set")) {
    View v = view();
    DValue value;
    if (!evaluate(&v, strtok(NULL, "\r\n"), EQ(cmd, "set"), &value)) {
      fputs("invalid expression, unavailable variable or RAM access\n", stderr);
      return -1;
    }
    if (remote.in && EQ(cmd, "set") &&
        !remote_write(&remote, &vm, value.address, value.type->size)) {
      disconnected = 1;
      return -1;
    }
    if (EQ(cmd, "ptype"))
      value_type(value.type);
    else
      value_show(&v, value);
    fputc('\n', stderr);
    return 0;
  }
  a = strtok(NULL, sep);
  b = strtok(NULL, sep);
  if (EQ(cmd, "break") || EQ(cmd, "tbreak") || EQ(cmd, "delete")) {
    unsigned id;
    char *condition = NULL;
    if (!a || (b && !EQ(b, "if")) || (b && EQ(cmd, "delete")))
      return -1;
    if (b && !(condition = strtok(NULL, "\r\n")))
      return -1;
    if (EQ(cmd, "delete") && *a == '#') {
      if (!number(a + 1, &x) || !x || x >= 256 || breaks[points[x].pc] != x)
        return -1;
      x = points[x].pc;
    } else if (!number(a, &x) && (!locations || !source_find(a, &x)))
      return -1;
    if (x >= state.size)
      return -1;
    if (EQ(cmd, "delete")) {
      breaks[x] = 0;
      return 0;
    }
    id = breaks[x];
    if (!id)
      for (id = 1; id < 256 && breaks[points[id].pc] == id; ++id) {
      }
    if (id == 256)
      return -1;
    breaks[x] = (unsigned char)id;
    points[id].pc = x;
    points[id].hits = 0;
    points[id].enabled = 1;
    points[id].temporary = EQ(cmd, "tbreak");
    strcpy(points[id].condition, condition ? condition : "");
    fprintf(stderr, "breakpoint set pc %lu (#%u)\n", U(x), id);
    source_show(x);
    return 0;
  }
  if (EQ(cmd, "info") && a && !b && EQ(a, "breakpoints")) {
    for (i = 1; i < 256; i++)
      if (breaks[points[i].pc] == i)
        fprintf(stderr, "#%lu %s%s pc %lu hits %lu %s\n", U(i),
                points[i].enabled ? "enabled" : "disabled",
                points[i].temporary ? " temporary" : "", U(points[i].pc),
                U(points[i].hits), points[i].condition);
    return 0;
  }
  if (EQ(cmd, "enable") || EQ(cmd, "disable")) {
    if (!a || b || !number(a, &x) || !x || x >= 256 ||
        breaks[points[x].pc] != x)
      return -1;
    points[x].enabled = EQ(cmd, "enable");
    return 0;
  }
  if (EQ(cmd, "info") && a && !b && EQ(a, "watches")) {
    for (i = 0; i < (Word)watch_count; ++i)
      if (watches[i].event || watches[i].size)
        fprintf(stderr, "#%lu %c address %lu length %lu\n", U(i + 1),
                watches[i].event ? 'e' : watches[i].mode, U(watches[i].start),
                U(watches[i].size));
    return 0;
  }
  if (EQ(cmd, "unwatch")) {
    if (!a) {
      while (watch_count)
        unwatch(watch_count - 1);
      return 0;
    }
    if (b || !number(a, &x) || !x || x > WATCHES)
      return -1;
    unwatch(x - 1);
    return 0;
  }
  if (a && !b &&
      (EQ(cmd, "watch") || EQ(cmd, "rwatch") || EQ(cmd, "cwatch") ||
       EQ(cmd, "addwatch")) &&
      !EQ(a, "event")) {
    View v = view();
    DValue value;
    if (!evaluate(&v, a, 0, &value) || !value.address)
      return -1;
    return watch_ram(value.address, value.type->size,
                     EQ(cmd, "addwatch") ? 'w' : *cmd, !EQ(cmd, "watch"));
  }
  if (EQ(cmd, "frame") || EQ(cmd, "up") || EQ(cmd, "down")) {
    if (b || (a && (!EQ(cmd, "frame") || !number(a, &x))))
      return -1;
    if (!a)
      x = EQ(cmd, "up")     ? selected + 1
          : EQ(cmd, "down") ? selected - 1
                            : selected;
    if (x > state.depth)
      return -1;
    selected = x;
    fprintf(stderr, "frame %lu pc %lu\n", U(x), U(view().pc));
    source_show(view().pc);
    return 0;
  }
  if (locations && !b) {
    View v = view();
    if (!a && (EQ(cmd, "args") || EQ(cmd, "locals") || EQ(cmd, "globals"))) {
      values_list(&v, EQ(cmd, "args") ? 'p' : *cmd);
      return 0;
    }
  }
  if (locations && EQ(cmd, "until") && a && !b) {
    if (number(a, &x) && mapped(state.pc)) {
      Word i;
      for (i = 1; i < state.size; i++)
        if (mapped(i) && locations[i].line == x &&
            locations[i].unit == locations[state.pc].unit &&
            !strcmp(locations[i].file, locations[state.pc].file))
          break;
      if (i == state.size)
        return -1;
      until_pc = i;
    } else if (!source_find(a, &until_pc))
      return -1;
    resume(UNTIL, LIMIT);
    return 0;
  }
  if (locations && EQ(cmd, "list") && !b) {
    if (a && !source_find(a, &x) && (!number(a, &x) || x >= state.size))
      return -1;
    source_list(a ? x : view().pc);
    return 0;
  }
  if (locations && EQ(cmd, "info") && a && EQ(a, "functions") && !b) {
    source_functions();
    return 0;
  }
  if (host && EQ(cmd, "watch") && a && EQ(a, "event")) {
    char *source = strtok(NULL, sep);
    if ((b && !number(b, &x)) || (source && !number(source, &y)) ||
        strtok(NULL, sep))
      return -1;
    unwatch(0);
    if (!watch_count)
      watch_count = 1;
    watches[0].event = 1;
    watches[0].filter_kind = b != NULL;
    watches[0].filter_source = source != NULL;
    watches[0].kind = x;
    watches[0].source = y;
    fputs("watching event delivery\n", stderr);
    return 0;
  }
  if (host && EQ(cmd, "event")) {
    CvmEvent event;
    if (!number(a, &event.kind) || !number(b, &event.source) ||
        !number(strtok(NULL, sep), &event.value) || strtok(NULL, sep))
      return -1;
    event.timestamp_ms = sim.millis;
    if (!cvm_event_post(&sim.events, &event))
      fputs("event dropped (queue full)\n", stderr);
    return 0;
  }
  if (strtok(NULL, sep) || (a && !number(a, &x)) || (b && !number(b, &y)))
    return -1;
  if (host && EQ(cmd, "devices") && !a) {
    show_devices();
  } else if (host && EQ(cmd, "i2c") && a) {
    if (!y || x >= sizeof sim.i2c || y > sizeof sim.i2c - x)
      return -1;
    for (i = 0; i < y; ++i) {
      if (!(i % 16))
        fprintf(stderr, "I2C 0x50 reg 0x%02lx:", U(x + i));
      fprintf(stderr, " %02x", (unsigned)sim.i2c[x + i]);
      if (i % 16 == 15 || i + 1 == y)
        fputc('\n', stderr);
    }
  } else if (host && EQ(cmd, "advance") && a && !b) {
    sim.millis += x;
  } else if (host && EQ(cmd, "events") && !a) {
    show_events();
  } else if (host && EQ(cmd, "gpio") && a && !b) {
    sim.input = x;
  } else if (host && EQ(cmd, "watch") && b && x == CVM_GPIO_OUTPUT && y == 4) {
    unwatch(0);
    if (!watch_count)
      watch_count = 1;
    watches[0].mode = 'w';
    watches[0].start = x;
    watches[0].size = y;
    fputs("watching GPIO_OUTPUT\n", stderr);
  } else if (EQ(cmd, "disasm")) {
    if (x >= state.size || !y || y > state.size - x)
      return -1;
    for (i = 0; i < y; i++)
      disasm(x + i, 0);
  } else if (EQ(cmd, "mem") || EQ(cmd, "watch") || EQ(cmd, "rwatch") ||
             EQ(cmd, "cwatch") || EQ(cmd, "addwatch")) {
    if (!b || !y || x >= vm.memory_size || y > vm.memory_size - x)
      return -1;
    if (EQ(cmd, "mem")) {
      for (i = 0; i < y; i++) {
        if (!(i % 16))
          fprintf(stderr, "data %lu:", U(x + i));
        fprintf(stderr, " %02x", (unsigned)memory[x + i]);
        if (i % 16 == 15 || i + 1 == y)
          fputc('\n', stderr);
      }
    } else {
      return watch_ram(x, y, EQ(cmd, "addwatch") ? 'w' : *cmd,
                       !EQ(cmd, "watch"));
    }
  } else if (EQ(cmd, "continue") || EQ(cmd, "c") || EQ(cmd, "next") ||
             EQ(cmd, "n") || EQ(cmd, "nexti") || EQ(cmd, "ni")) {
    if (b || (a && !x))
      return -1;
    resume(*cmd != 'n'                         ? RUN
           : EQ(cmd, "ni") || EQ(cmd, "nexti") ? NEXT
                                               : OVER,
           a ? x : LIMIT);
  } else if (a)
    return -1;
  else if (EQ(cmd, "quit") || EQ(cmd, "q"))
    return 1;
  else if (EQ(cmd, "step") || EQ(cmd, "s"))
    resume(LINE, LIMIT);
  else if (EQ(cmd, "stepi") || EQ(cmd, "si"))
    resume(STEP, 1);
  else if (EQ(cmd, "finish"))
    resume(FINISH, LIMIT);
  else if (EQ(cmd, "where"))
    where();
  else if (EQ(cmd, "bt"))
    backtrace();
  else if (EQ(cmd, "help"))
    help();
  else if (EQ(cmd, "screen"))
    panel(0);
  else if (EQ(cmd, "restart") || EQ(cmd, "run")) {
    selected = 0;
    memset(memory, 0, sizeof memory);
    if (host)
      sim_reset(&sim);
    cvm_start_host(&state, &vm, image, length, host);
    if (remote.in) {
      Word steps = 0;
      if (!remote_run(&remote, &state, &steps, NULL, 0)) {
        disconnected = 1;
        return -1;
      }
    }
    if (EQ(cmd, "run") && !check_break())
      resume(RUN, LIMIT);
    else
      where();
  } else if (EQ(cmd, "regs")) {
    fprintf(stderr, "depth %lu sp %lu pending %lu\n", U(state.depth),
            U(state.sp), U(state.nargs));
    for (i = 0; i < state.count; i++)
      show_reg(i, regs[state.base + i]);
    if (!state.entering)
      for (i = 0; i < state.nargs; i++)
        fprintf(stderr, "arg %lu = 0x%08lx\n", U(i),
                U(regs[state.base + state.count + i]));
  } else
    return -1;
  return 0;
}

static void usage(void) {
  fputs("usage: cvmdbg [--target vm|sim|sim-f446re|sim-pico2] [--console "
        "stdio|uart] [-x commands] "
        "[--input bytes] [--tui] [--remote TX RX] "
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
      (unsigned long)n > 20UL + MEMORY + 16UL * MAX_CODE || fseek(f, 0, SEEK_SET)) {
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

int main(int argc, char **argv) {
  char line[256];
  HostOptions options = {0};
  FILE *commands = stdin, *guest = NULL;
  const char *script = NULL, *data = NULL, *tx = NULL, *rx = NULL;
  int i, rc = 0, tui = 0, active = 0;
  if (argc == 2 && EQ(argv[1], "--help")) {
    usage();
    help();
    return 0;
  }
  for (i = 1; i < argc - 1; i++) {
    if (EQ(argv[i], "--remote") && i + 2 < argc - 1 && !tx) {
      tx = argv[++i];
      rx = argv[++i];
    } else if (EQ(argv[i], "--tui"))
      tui = 1;
    else if (EQ(argv[i], "-x"))
      script = argv[++i];
    else if (EQ(argv[i], "--input"))
      data = argv[++i];
    else if (!host_option(argv, &i, &options)) {
      usage();
      return 2;
    }
  }
  if ((tx && options.profile) || i != argc - 1 || argv[i][0] == '-' ||
      (options.uart_console && !options.profile)) {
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
  if (options.profile && !host) {
    fputs("invalid simulator board mapping\n", stderr);
    rc = 125;
    goto done;
  }
  if (!load(argv[i])) {
    rc = 125;
    goto done;
  }
  if (tx) {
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
    fputs("\033[?1049h\033[2J\033[13;r\033[13;1H", stderr);
    active = 1;
  }
  fprintf(stderr, "%lu instructions, type help for commands\n", U(state.size));
  where();
  for (;;) {
    int action;
    interrupted = 0;
    if (tui)
      panel(1);
    if (!script)
      fputs("cvmdbg> ", stderr);
    if (!fgets(line, sizeof line, commands)) {
      if (interrupted) {
        clearerr(commands);
        continue;
      }
      break;
    }
    if (!strchr(line, '\n') && !feof(commands)) {
      int ch;
      do {
        ch = getc(commands);
      } while (ch != EOF && ch != '\n');
      action = -1;
    } else
      action = command(line);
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
