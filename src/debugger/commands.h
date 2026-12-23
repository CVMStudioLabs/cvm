/** @file
 * @brief Command handlers share the session owned by dbg.c. */
#ifndef CVM_COMMANDS_H
#define CVM_COMMANDS_H
/* Render the exact binary fraction, even on hosts with 32-bit long.
   Left-aligning the remainder gives the next digit in the high word of
   remainder * 10. Split the product into half words to recover that digit. */
static void show_fixed(Word raw, int bits) {
  int negative = (raw >> 31) != 0;
  Word magnitude = negative ? 0u - raw : raw;
  Word fraction = bits ? magnitude << (32 - bits) : 0;
  int digits = 0;
  fprintf(stderr, "0x%08lx Q%d.%d %s%lu.", U(raw), 32 - bits, bits,
          negative ? "-" : "", U(magnitude >> bits));
  while (fraction || digits < 4) {
    Word high = (fraction >> 16) * 10 + (((fraction & 65535u) * 10) >> 16);
    fputc('0' + (int)(high >> 16), stderr);
    fraction *= 10;
    digits++;
  }
}

static void help(void) {
  fputs("fixed fractional-bits expression | signed Q format (0..31 bits)\n", stderr);
  fputs("break|tbreak location [if condition] | info breakpoints | "
        "enable|disable ID\n"
        "watch|addwatch|rwatch|cwatch object | info watches | unwatch [ID]\n",
        stderr);
  fputs("history | !! | !number | complete prefix | run | screen | Ctrl-C to "
        "interrupt execution\n",
        stderr);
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
        "sim only: display | controls | control address name value\n          "
        "devices | "
        "gpio mask | watch 0x40020014 4\n"
        "          event kind source value | events | advance ms\n"
        "          watch event [kind [source]] | i2c reg [count] | temperature "
        "C\n",
        stderr);
}

/* Return 1 to exit, -1 for a command error, 0 to keep reading. */
static int command(char *line, char *request) {
  const char *sep = " \t\r\n";
  char *cmd = strtok(line, sep), *a, *b;
  Word x = state.pc, y = 1, i;
  if (!cmd || *cmd == '#')
    return 0;
  if (EQ(cmd, "fixed")) {
    View v = view();
    DValue value;
    if (!number(strtok(NULL, sep), &x) || x > 31 ||
        !evaluate(&v, strtok(NULL, "\r\n"), 0, &value) ||
        value.type->kind != 'i')
      return -1;
    show_fixed(value.value, (int)x);
    fputc('\n', stderr);
    return 0;
  }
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
                     EQ(cmd, "addwatch") ? 'w' : *cmd, !EQ(cmd, "watch"),
                     local_end(&v, value.address));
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
    if (*a == '@') {
      if (!number(a + 1, &x) || !mapped(x))
        return -1;
      until_pc = x;
    } else if (number(a, &x) && mapped(state.pc)) {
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
  if (sim.profile && EQ(cmd, "watch") && a && EQ(a, "event")) {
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
  if (sim.profile && EQ(cmd, "display") && !a && cvm_sim_find(&sim.bus, sim.oled_address)) {
    sim_preview(&sim, stderr);
    return 0;
  }
  if (sim.profile && EQ(cmd, "controls") && !a) {
    show_controls();
    return 0;
  }
  if (sim.profile && EQ(cmd, "control")) {
    char *value = strtok(NULL, sep), *end;
    long n;
    if (!number(a, &x) || !b || !value || strtok(NULL, sep))
      return -1;
    errno = 0;
    n = strtol(value, &end, 10);
    if (errno || *end || n < INT_MIN || n > INT_MAX)
      return -1;
    return cvm_sim_set(&sim.bus, x, b, (int)n);
  }
  if (sim.profile && EQ(cmd, "temperature")) {
    int celsius;
    if (b || !sim_parse_temperature(a, &celsius))
      return -1;
    if (cvm_sim_find(&sim.bus, 0x48) == &sim.tmp102.device)
      return cvm_sim_set(&sim.bus, 0x48, "temperature16", celsius * 16);
    return cvm_sim_set(&sim.bus, 0x4c, "temperature", celsius);
  }
  if (sim.profile && EQ(cmd, "event")) {
    CvmEvent event;
    if (!number(a, &event.kind) || !number(b, &event.source) ||
        !number(strtok(NULL, sep), &event.value) || strtok(NULL, sep))
      return -1;
    event.timestamp_ms = sim.millis;
    if (!cvm_event_post(&sim.events, &event)) {
      fputs("event dropped (queue full)\n", stderr);
      if (request)
        *request = 0;
    }
    return 0;
  }
  if (strtok(NULL, sep) || (a && !number(a, &x)) || (b && !number(b, &y)))
    return -1;
  if (sim.profile && EQ(cmd, "devices") && !a) {
    show_devices();
  } else if (sim.profile && EQ(cmd, "i2c") && a) {
    if (!y || x >= sizeof sim.i2c || y > sizeof sim.i2c - x)
      return -1;
    for (i = 0; i < y; ++i) {
      if (!(i % 16))
        fprintf(stderr, "I2C 0x50 reg 0x%02lx:", U(x + i));
      fprintf(stderr, " %02x", (unsigned)sim.i2c[x + i]);
      if (i % 16 == 15 || i + 1 == y)
        fputc('\n', stderr);
    }
  } else if (sim.profile && EQ(cmd, "advance") && a && !b) {
    sim_advance(&sim, x);
  } else if (sim.profile && EQ(cmd, "events") && !a) {
    show_events();
  } else if (sim.profile && EQ(cmd, "gpio") && a && !b) {
    sim.input = x;
  } else if (sim.profile && EQ(cmd, "watch") && b && x == CVM_GPIO_OUTPUT && y == 4) {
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
                       !EQ(cmd, "watch"), 0);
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
    expire_watches(1);
    memset(&answers, 0, sizeof answers);
    selected = 0;
    memset(memory, 0, sizeof memory);
    if (sim.profile)
      sim_reset(&sim);
    hosted_close(&sim);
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

/** Recall commands before tokenization destroys the original spelling. */
static int dispatch(char *line, char *request) {
  static char history[32][256];
  static unsigned long total;
  static const char *names[] = {
      "display",     "controls", "control",  "advance", "args",   "addwatch",
      "break",       "bt",       "continue", "cwatch",  "delete", "devices",
      "disable",     "disasm",   "down",     "enable",  "event",  "events",
      "finish",      "frame",    "globals",  "gpio",    "help",   "history",
      "temperature", "i2c",      "info",     "list",    "locals", "mem",
      "next",        "nexti",    "print",    "ptype",   "quit",   "regs",
      "restart",     "run",      "rwatch",   "screen",  "set",    "step",
      "stepi",       "until",    "unwatch",  "up",      "watch",  "where",
      NULL};
  unsigned long i, oldest = total > 32 ? total - 32 : 0;
  char *start = line + strspn(line, " \t");
  size_t n = strcspn(start, "\r\n");
  start[n] = 0;
  if (!n || *start == '#')
    return 0;
  if (EQ(start, "history")) {
    for (i = oldest; i < total; i++)
      fprintf(stderr, "%lu  %s\n", i + 1, history[i % 32]);
    return 0;
  }
  if (!strncmp(start, "complete ", 9)) {
    for (i = 0; names[i]; i++)
      if (!strncmp(start + 9, names[i], n - 9))
        fprintf(stderr, "%s\n", names[i]);
    return 0;
  }
  if (*start == '!') {
    Word number_id;
    if (EQ(start, "!!"))
      i = total;
    else if (number(start + 1, &number_id))
      i = number_id;
    else
      return -1;
    if (i <= oldest || i > total)
      return -1;
    strcpy(line, history[(i - 1) % 32]);
    start = line;
  }
  if (request) {
    size_t length = strcspn(start, " \t");
    strcpy(request, start);
    if (state.status != CVM_READY && sim.profile) {
      char verb[256];
      memcpy(verb, start, length);
      verb[length] = 0;
      if (EQ(verb, "control") || EQ(verb, "temperature") || EQ(verb, "gpio") ||
          EQ(verb, "event") || EQ(verb, "advance"))
        return -1;
    }
  }
  strcpy(history[total++ % 32], start);
  return command(start, request);
}
#endif
