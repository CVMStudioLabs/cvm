/* Hosted instruction debugger. Guest output owns stdout. */
#include "debug.h"
#include "debugger/expr.h"
#include "debugger/source.h"
#include "debugger/values.h"
#include "isa.h"
#include "names.h"
#include "sim.h"
#include <errno.h>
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
static Word selected;
static View view(void) {
  View v;
  v.state = &state;
  v.frame = selected;
  v.pc = selected ? frames[state.depth - selected].pc - 1 : state.pc;
  v.sp = selected ? frames[state.depth - selected].sp : state.sp;
  return v;
}
static Sim sim;
static const CvmHost *host;

static struct {
  Word start, size;
  int event, filter_kind, filter_source;
  Word kind, source;
  unsigned char *before;
} watch;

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
static Word snapshot(const CvmInstruction *ins, Word *start) {
  Word *r = regs + state.base, addr, n, end;
  if (host && ins->op == NATIVE && ins->b == CVM_EVENT_POLL && ins->c == 1 &&
      state.nargs == 1) {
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
  *start = addr > watch.start ? addr : watch.start;
  end = addr + n;
  if (end > watch.start + watch.size)
    end = watch.start + watch.size;
  if (end <= *start)
    return 0;
  memcpy(watch.before, memory + *start, end - *start);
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
    Word pc = state.pc, start = 0, n = 0, i;
    Word previous = sim.output, writes = sim.writes;
    CvmEvent pending;
    int match = 0;
    if ((watch.event || (watch.size && watch.start < MEMORY)) &&
        !cvm_decode(&state, pc, &ins)) {
      if (!watch.event)
        n = snapshot(&ins, &start);
      /* Only a guest poll can remove the oldest record in this simulator. */
      else if (ins.op == NATIVE && ins.b == CVM_EVENT_POLL &&
               cvm_events_inspect(&sim.events, NULL, &pending))
        match = (!watch.filter_kind || pending.kind == watch.kind) &&
                (!watch.filter_source || pending.source == watch.source);
    }
    if (cvm_step(&state) != CVM_READY)
      break;
    if (match && regs[state.base + ins.a]) {
      fprintf(stderr, "delivered at pc %lu ", U(pc));
      show_event(&pending);
      break;
    }
    /* Inspect the simulator directly, never re-read a device for display. */
    if (watch.size && watch.start == CVM_GPIO_OUTPUT && writes != sim.writes) {
      fprintf(stderr, "write at pc %lu GPIO_OUTPUT: 0x%08lx -> 0x%08lx\n",
              U(pc), U(previous), U(sim.output));
      break;
    }
    /* Empty polls leave RAM untouched. A successful poll returns one. */
    if (n && (ins.op != NATIVE || regs[state.base + ins.a])) {
      fprintf(stderr, "write at pc %lu data %lu length %lu\n", U(pc), U(start),
              U(n));
      for (i = 0; i < n; i++)
        if (watch.before[i] != memory[start + i]) {
          fprintf(stderr, "data %lu: %02x -> %02x\n", U(start + i),
                  (unsigned)watch.before[i], (unsigned)memory[start + i]);
          break;
        }
      if (i == n)
        fprintf(stderr, "bytes unchanged\n");
      break;
    }
    if (mode == STEP)
      break;
    if (state.pc < state.size && breaks[state.pc]) {
      fprintf(stderr, "breakpoint at pc %lu\n", U(state.pc));
      break;
    }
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
    if (EQ(cmd, "ptype"))
      value_type(value.type);
    else
      value_show(&v, value);
    fputc('\n', stderr);
    return 0;
  }
  a = strtok(NULL, sep);
  b = strtok(NULL, sep);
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
  if (locations && (EQ(cmd, "break") || EQ(cmd, "delete")) && a && !b &&
      !number(a, &x)) {
    if (!source_find(a, &x))
      return -1;
    breaks[x] = (unsigned char)EQ(cmd, "break");
    source_show(x);
    return 0;
  }
  if (host && EQ(cmd, "watch") && a && EQ(a, "event")) {
    char *source = strtok(NULL, sep);
    if ((b && !number(b, &x)) || (source && !number(source, &y)) ||
        strtok(NULL, sep))
      return -1;
    watch.size = 0;
    watch.event = 1;
    watch.filter_kind = b != NULL;
    watch.filter_source = source != NULL;
    watch.kind = x;
    watch.source = y;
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
    watch.event = 0;
    watch.start = x;
    watch.size = y;
    fputs("watching GPIO_OUTPUT\n", stderr);
  } else if (EQ(cmd, "disasm")) {
    if (x >= state.size || !y || y > state.size - x)
      return -1;
    for (i = 0; i < y; i++)
      disasm(x + i, 0);
  } else if (EQ(cmd, "break") || EQ(cmd, "delete")) {
    if (!a || b || x >= state.size)
      return -1;
    breaks[x] = (unsigned char)EQ(cmd, "break");
    fprintf(stderr, "breakpoint %s pc %lu\n", breaks[x] ? "set" : "deleted",
            U(x));
  } else if (EQ(cmd, "mem") || EQ(cmd, "watch")) {
    if (!b || !y || x >= MEMORY || y > MEMORY - x)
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
      unsigned char *buf = realloc(watch.before, y);
      if (!buf)
        return -1;
      watch.before = buf;
      watch.event = 0;
      watch.start = x;
      watch.size = y;
      fprintf(stderr, "watching data %lu length %lu\n", U(x), U(y));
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
  else if (EQ(cmd, "unwatch")) {
    watch.event = 0;
    watch.size = 0;
  } else if (EQ(cmd, "help"))
    help();
  else if (EQ(cmd, "restart")) {
    selected = 0;
    memset(memory, 0, sizeof memory);
    if (host)
      sim_reset(&sim);
    cvm_start_host(&state, &vm, image, length, host);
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
        "[--input bytes] "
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
      n > 20L + MEMORY + 16L * MAX_CODE || fseek(f, 0, SEEK_SET)) {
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
  const char *script = NULL, *data = NULL;
  int i, rc = 0;
  if (argc == 2 && EQ(argv[1], "--help")) {
    usage();
    help();
    return 0;
  }
  for (i = 1; i < argc - 1; i++) {
    if (EQ(argv[i], "-x"))
      script = argv[++i];
    else if (EQ(argv[i], "--input"))
      data = argv[++i];
    else if (!host_option(argv, &i, &options)) {
      usage();
      return 2;
    }
  }
  if (i != argc - 1 || argv[i][0] == '-' ||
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
  fprintf(stderr, "%lu instructions, type help for commands\n", U(state.size));
  where();
  for (;;) {
    int action;
    if (!script)
      fputs("cvmdbg> ", stderr);
    if (!fgets(line, sizeof line, commands))
      break;
    if (!strchr(line, '\n') && !feof(commands)) {
      int ch;
      do {
        ch = getc(commands);
      } while (ch != EOF && ch != '\n');
      action = -1;
    } else
      action = command(line);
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
  if (commands != stdin)
    fclose(commands);
  if (guest)
    fclose(guest);
  source_free();
  free(breaks);
  free(watch.before);
  free(image);
  return rc;
}
