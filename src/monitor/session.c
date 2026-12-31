/** @file Run guests between requests. Never block a VM callback on a terminal.
 */
#include "session.h"
#include <string.h>
#define IS(s) (!strcmp(v[0], s))
char response[RESPONSE];
static CvmState state;
static char selected[NAME_BYTES];
static unsigned char input[512], output[4096];
static unsigned in_count, out_count;
static Word dropped;
static int paused;
static Word breakpoint, retained;
int running;
static const char *reason = "idle";

static int read_byte(void *ctx) {
  int c;
  (void)ctx;
  if (!in_count)
    return -1;
  c = input[0];
  memmove(input, input + 1, --in_count);
  return c;
}
static int write_byte(int c, void *ctx) {
  (void)ctx;
  if (out_count == sizeof output) {
    dropped++;
    return -1;
  }
  output[out_count++] = (unsigned char)c;
  return c;
}
int cell_session(void) { return retained != 0; }
int active(void) { return paused || running; }
void session_reset(void) {
  running = paused = 0;
  retained = 0;
  breakpoint = 0;
  reason = "idle";
  vm.result = 0;
  selected[0] = 0;
  in_count = out_count = 0;
  dropped = 0;
  reset_devices();
  memset(&state, 0, sizeof state);
}
const char *start_guest(const char *name) {
  const Slot *slot = lookup_image(name);
  const char *error;
  if (!slot)
    return "unknown application";
  retained = 0;
  reset_devices();
  vm.input = read_byte;
  vm.output = write_byte;
  vm.context = NULL;
  memset(vm.memory, 0, vm.memory_size);
  vm.result = 0;
  out_count = 0;
  dropped = 0;
  error = prepare(&state, slot);
  if (error) {
    session_reset();
    return error;
  }
  breakpoint = 0;
  strcpy(selected, slot->name);
  running = 1;
  paused = 0;
  reason = "running";
  return NULL;
}
static void stopped(void) {
  running = paused = 0;
  in_count = 0;
  reason = state.status == CVM_HALTED ? "halted" : "trapped";
}
void tick(void) {
  unsigned i;
  if (!running)
    return;
#ifndef CVM_PICO2
  if (!breakpoint) {
    if (cvm_slice(&state, 256, NULL) != CVM_READY)
      stopped();
    return;
  }
#endif
  for (i = 0; i < 256 && !delay_pending(); i++) {
    if (cvm_step(&state) != CVM_READY) {
      stopped();
      return;
    }
    if (breakpoint && state.pc == breakpoint) {
      paused = 1;
      running = 0;
      reason = "breakpoint";
      return;
    }
  }
}
static void registers_page(Word start) {
  Word i;
  sprintf(response, "pc=%lu depth=%lu count=%lu", (unsigned long)state.pc,
          (unsigned long)state.depth, (unsigned long)state.count);
  for (i = start; i < state.count && i - start < 32; i++)
    sprintf(response + strlen(response), " R%lu=%08lx", (unsigned long)i,
            (unsigned long)vm.regs[state.base + i]);
}
static void drain(int raw) {
  unsigned i, n = out_count > 256 ? 256 : out_count;
  if (raw) {
    if (out_count)
      fwrite(output, 1, out_count, stdout);
    out_count = 0;
  } else {
    strcpy(response, "DATA ");
    for (i = 0; i < n; i++)
      sprintf(response + 5 + 2 * i, "%02x", (unsigned)output[i]);
    out_count -= n;
    memmove(output, output + n, out_count);
  }
}
const char *control(int n, char **v) {
  Word value = 0;
#ifndef CVM_PICO2
  if (n == 1 && IS("BOARD") && sim.profile) {
    sprintf(response, "GP25 %s time=%lu ms writes=%lu",
            sim.output & ((Word)1 << 25) ? "HIGH" : "LOW",
            (unsigned long)sim.millis, (unsigned long)sim.writes);
    return NULL;
  }
#endif
  /* Only retained guest data words, never stack, code or native addresses. */
  if (n == 2 && ((IS("GWORD") && paused) || (IS("GVALUE") && !active())) &&
      retained >= 20 &&
      number(v[1], &value) && value >= 16 && !(value & 3) &&
      value <= retained - 4) {
    const unsigned char *p = vm.memory + value;
    Word w = p[0] | ((Word)p[1] << 8) | ((Word)p[2] << 16) | ((Word)p[3] << 24);
    sprintf(response, "%lu", (unsigned long)w);
    return NULL;
  }
  if (n == 2 && IS("LOCAL") && paused && retained && !state.entering &&
      number(v[1], &value) && value >= 4 && state.sp >= retained &&
      value <= state.sp - retained) {
    unsigned char *p = vm.memory + state.sp - value;
    Word w = p[0] | ((Word)p[1] << 8) | ((Word)p[2] << 16) | ((Word)p[3] << 24);
    sprintf(response, "%lu", (unsigned long)w);
    return NULL;
  }
  if (n == 3 && IS("CELL") && !active() && number(v[1], &value) &&
      (!strcmp(v[2], "RUN") || !strcmp(v[2], "DEBUG"))) {
    const char *error;
    if (value != retained)
      return "session mismatch";
    error = load_cell(&state, value);
    if (error)
      return error;
    retained = state.sp;
    vm.input = read_byte;
    vm.output = write_byte;
    vm.context = NULL;
    selected[0] = 0;
    out_count = 0;
    dropped = breakpoint = 0;
    paused = !strcmp(v[2], "DEBUG");
    running = !paused;
    reason = paused ? "paused" : "running";
    return NULL;
  }
  if (n == 2 && IS("DEBUG") && !active()) {
    const char *error = start_guest(v[1]);
    if (error)
      return error;
    paused = 1;
    running = 0;
    reason = "paused";
  } else if (n == 2 && IS("BREAK") && paused && number(v[1], &value) &&
             value < state.size) {
    breakpoint = value;
  } else if (n == 1 && IS("STEP") && paused && !delay_pending()) {
    if (cvm_step(&state) != CVM_READY)
      stopped();
    else
      reason = "paused";
  } else if (IS("REGS") && paused &&
             (n == 1 ||
              (n == 2 && number(v[1], &value) && value < state.count))) {
    registers_page(value);
  } else if (n == 1 && IS("STATUS")) {
    sprintf(response, "%s app=%s pc=%lu result=%lu pending=%u dropped=%lu %s",
            reason, selected[0] ? selected : "-", (unsigned long)state.pc,
            (unsigned long)vm.result, out_count, (unsigned long)dropped,
            state.error ? state.error : "");
  } else if (n == 1 && IS("DEVICES")) {
#ifdef CVM_PICO2
    strcpy(response,
           "pico2 GP25 timer fixed float I2C0 GP4/GP5 allowed=48,3c,3d,38");
#else
    sprintf(response, "sim-pico2 GP25 TMP102@48 SSD1306@%lx",
            (unsigned long)sim.oled_address);
#endif
  } else if (n == 1 && (IS("READ") || IS("CONSOLE"))) {
    drain(IS("CONSOLE"));
  } else if (n == 2 && IS("INPUT")) {
    int count = unhex(v[1], input + in_count, sizeof input - in_count);
    if (count < 1)
      return "invalid input or queue full";
    in_count += count;
  } else if (n == 1 && (IS("RESET") || IS("REBOOT"))) {
    session_reset();
    if (IS("REBOOT") && store.boot)
      return start_guest(store.slots[store.boot - 1].name);
  } else if (n == 1 && IS("STOP") && active()) {
    paused = running = 0;
    in_count = 0;
    retained = 0;
    reason = "stopped";
    reset_devices();
  } else if (n == 1 && IS("PAUSE") && running) {
    paused = 1;
    running = 0;
    reason = "paused";
  } else if (n == 1 && IS("CONTINUE") && paused) {
    paused = 0;
    running = 1;
    reason = "running";
  } else if (n == 1 && IS("RESTART") && selected[0]) {
    running = paused = 0;
    in_count = 0;
    return start_guest(selected);
  } else if (n == 2 && IS("RUN") && !active())
    return start_guest(v[1]);
  else
    return "invalid command or state";
  return NULL;
}
