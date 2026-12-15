/* Interleave two sessions over one immutable image. Each VM owns its I/O,
   board, device state, register windows and memory. */
#include "debug.h"
#include "sim.h"
#include <string.h>

typedef struct {
  Sim sim;
  Cvm vm;
  CvmState state;
  CvmBufferConsole console;
  Word regs[128];
  Frame frames[8];
  unsigned char memory[512], output[64];
} Session;

static int start(Session *s, char *target, const unsigned char *image,
                 size_t size) {
  HostOptions options = {0};
  const CvmHost *host;
  char *argv[2];
  int index = 0;
  argv[0] = "--target";
  argv[1] = target;
  if (!host_option(argv, &index, &options))
    return 0;
  s->vm.memory = s->memory;
  s->vm.memory_size = sizeof s->memory;
  s->vm.regs = s->regs;
  s->vm.register_count = sizeof s->regs / sizeof s->regs[0];
  s->vm.frames = s->frames;
  s->vm.frame_count = sizeof s->frames / sizeof s->frames[0];
  host = hosted_init(&s->sim, &s->vm, &options, NULL);
  s->console.output = s->output;
  s->console.capacity = sizeof s->output;
  cvm_console_buffer(&s->vm, &s->console);
  return host &&
         cvm_start_host(&s->state, &s->vm, image, size, host) == CVM_READY;
}

static int matches(Session *s, const char *expected, Word output, Word writes) {
  return s->state.status == CVM_HALTED && s->vm.result == 0 &&
         s->sim.output == output && s->sim.writes == writes &&
         s->console.used == strlen(expected) &&
         !memcmp(s->output, expected, s->console.used);
}

int main(int argc, char **argv) {
  static Session a, b;
  unsigned char image[4096];
  size_t size = fread(image, 1, sizeof image, stdin);
  int i, events = argc == 2 && !strcmp(argv[1], "events");
  CvmEvent e = {1, CVM_BUTTON_USER, 'A', 10};
  if (ferror(stdin) || !feof(stdin) || !start(&a, "sim-f446re", image, size) ||
      !start(&b, "sim-pico2", image, size))
    return 1;
  if (events) {
    if (!cvm_event_post(&a.sim.events, &e))
      return 1;
    e.value = 'B';
    if (!cvm_event_post(&b.sim.events, &e))
      return 1;
  }
  a.sim.input = 0;
  for (i = 0;
       i < 1000 && (a.state.status == CVM_READY || b.state.status == CVM_READY);
       ++i) {
    cvm_step(&a.state);
    cvm_step(&b.state);
  }
  if (events)
    return !(matches(&a, "A", 0, 0) && matches(&b, "B", 0, 0));
  return !(matches(&a, "LED on\nbutton pressed\n", 0x20, 1) &&
           matches(&b, "LED on\nno button\n", 0x02000000U, 1));
}
