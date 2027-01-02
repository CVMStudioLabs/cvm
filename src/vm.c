#ifndef _WIN32
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#endif
#include "tool_version.h"
#include "bundle.h"
#include "checksum.h"
#include "cvm.h"
#include "debug.h"
#include "names.h"
#include "profile.h"
#include "sim.h"
#include <errno.h>
#ifdef _WIN32
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <time.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef CVM_FRAMES
#define CVM_FRAMES 1024
#endif
static unsigned char memory[MEMORY];
static Word regs[MAX_REGS];
static Frame frames[CVM_FRAMES];
static void report(const CvmProfile *p) {
  Word i;
  fprintf(stderr,
          "instructions %lu\npeak_registers %lu\npeak_stack_bytes "
          "%lu\npeak_frames %lu\n",
          p->instructions, (unsigned long)p->registers,
          (unsigned long)p->stack_bytes, (unsigned long)p->frames);
  for (i = 0; i <= LAST_OPCODE; i++)
    if (p->opcodes[i])
      fprintf(stderr, "opcode %s %lu\n", opcode_names[i], p->opcodes[i]);
  for (i = 0; i < p->pc_capacity; i++)
    if (p->pc_counts[i])
      fprintf(stderr, "pc %lu %lu\n", (unsigned long)i, p->pc_counts[i]);
}
static int parse_limit(const char *text, Word ceiling, Word *out) {
  char *end;
  unsigned long value;
  errno = 0;
  value = strtoul(text, &end, 0);
  if (errno || *text == '-' || *end || !value || value > ceiling)
    return 0;
  *out = (Word)value;
  return 1;
}

/* Static bounds for a single activation. Recursive depth depends on input. */
static const char *resources(Cvm *vm, const unsigned char *image, size_t length,
                             const CvmHost *host) {
  CvmState s;
  CvmInstruction ins;
  Word i, locals = 0, window = 0;
  if (cvm_start_host(&s, vm, image, length, host) == CVM_TRAPPED)
    return s.error;
  for (i = 0; i < s.size; i++) {
    const char *err = cvm_decode(&s, i, &ins);
    if (err)
      return err;
    if (ins.op == ENTER) {
      if (ins.a > window)
        window = ins.a;
      if (ins.c > locals)
        locals = ins.c;
    }
  }
  printf("checksum %08lx\n", (unsigned long)cvm_checksum(image, length));
  printf("image_bytes %lu\ninitial_ram_bytes %lu\ninstructions %lu\n"
         "largest_local_bytes %lu\nlargest_register_window %lu\n"
         "ram_limit %lu\nregister_limit %lu\nframe_limit %lu\n"
         "configured_buffer_bytes %lu\n",
         (unsigned long)length, (unsigned long)s.sp, (unsigned long)s.size,
         (unsigned long)locals, (unsigned long)window,
         (unsigned long)vm->memory_size, (unsigned long)vm->register_count,
         (unsigned long)vm->frame_count,
         (unsigned long)(vm->memory_size + vm->register_count * sizeof(Word) +
                         vm->frame_count * sizeof(Frame)));
  return NULL;
}

/** Write one bounded frame. Studio samples this file between delays. */
static const char *write_snapshot(Sim *s, const char *path) {
  FILE *out = fopen(path, "wb");
  int failed;
  if (!out)
    return "cannot open board snapshot";
  sim_snapshot(s, out);
  failed = ferror(out);
  if (fclose(out) || failed)
    return "cannot write board snapshot";
  return NULL;
}

/** Pace explicit simulated delays, leaving instruction execution unrestricted. */
static int pace_delay(void *context, Word duration) {
  Sim *s = context;
  if (s->live_snapshot && write_snapshot(s, s->live_snapshot))
    return -1;
  /* Keep even the maximum guest word distinct from Windows INFINITE. */
  while (duration) {
    Word ms = duration > 60000 ? 60000 : duration;
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec request, remaining;
    request.tv_sec = ms / 1000;
    request.tv_nsec = (long)(ms % 1000) * 1000000L;
    while (nanosleep(&request, &remaining)) {
      if (errno != EINTR)
        return -1;
      request = remaining;
    }
#endif
    duration -= ms;
  }
  return 0;
}

int main(int argc, char **argv) {
  Word budget = 0, expected = 0;
  int require_hash = 0;
  int verify = 0, realtime = 0;
  int bundled = argc == 1, pack = argc == 3 && !strcmp(argv[1], "--pack");
  int inspect = 0, profiling = 0, detail = 0, i;
  const char *capture = NULL, *snapshot = NULL;
  HostOptions options = {0};
  Sim sim;
  const CvmHost *host = NULL;
  const char *usage =
      "usage: cvm --float-support\n       cvm [--files] [--target "
      "vm|sim|sim-f446re|sim-pico2|sim-feather|sim-esp32p4] [--tmp102 C] [--emc2101 C] [--ssd1306[=0x3c|0x3d]] "
      "[--replay FILE] "
      "[--console stdio|uart] "
      "[--ram BYTES] [--registers WORDS] [--frames COUNT] "
      "[--expect HEX] [--budget COUNT] [--verify] "
      "[--real-time] [--snapshot FILE] [--capture FILE] [--resources|--profile|--profile-pc] file.cvm\n";
  CvmProfile profile = {0};
  FILE *f;
  long n;
  unsigned char *image;
  const char *err;
  Cvm vm = {memory,     MEMORY, regs, MAX_REGS, frames,
            CVM_FRAMES, NULL,   NULL, NULL,     0};
  if (argc == 2 && !strcmp(argv[1], "--float-support")) {
    CvmHal probe;
    cvm_hal_init(&probe);
    puts(cvm_hal_float(&probe, &vm) ? "disabled" : "enabled");
    return 0;
  }
  if (version_requested(argc, argv))
    return 0;
  /* A guest can prompt for input without first writing a newline. */
  if (getenv("CVM_STUDIO_CONSOLE"))
    setvbuf(stdout, NULL, _IONBF, 0);
  if (argc == 2 && !strcmp(argv[1], "--help")) {
    fputs(usage, stdout);
    return 0;
  }
  for (i = pack ? 2 : 1; i < argc - 1; i++) {
    if (!strcmp(argv[i], "--real-time")) {
      realtime = 1;
      continue;
    }
    if (!strcmp(argv[i], "--snapshot")) {
      if (snapshot || ++i >= argc - 1)
        return 2;
      snapshot = argv[i];
      continue;
    }
    if (!strcmp(argv[i], "--capture")) {
      if (capture || ++i >= argc - 1)
        return 2;
      capture = argv[i];
      continue;
    }
    if (!strcmp(argv[i], "--expect")) {
      char *end;
      unsigned long hash;
      if (++i >= argc - 1 || argv[i][0] == '-')
        return 2;
      errno = 0;
      hash = strtoul(argv[i], &end, 16);
      if (errno || end == argv[i] || *end || hash > 4294967295UL)
        return 2;
      expected = (Word)hash;
      require_hash = 1;
    } else if (!strcmp(argv[i], "--verify"))
      verify = 1;
    else if (!strcmp(argv[i], "--budget")) {
      if (i + 1 >= argc - 1 || !parse_limit(argv[++i], (Word)-1, &budget)) {
        fputs("invalid instruction budget\n", stderr);
        return 2;
      }
    } else if (!strcmp(argv[i], "--resources"))
      inspect = 1;
    else if (!strcmp(argv[i], "--ram") || !strcmp(argv[i], "--registers") ||
             !strcmp(argv[i], "--frames")) {
      Word *field = !strcmp(argv[i], "--ram")      ? &vm.memory_size
                    : !strcmp(argv[i], "--frames") ? &vm.frame_count
                                                   : &vm.register_count;
      if (i + 1 >= argc - 1 || !parse_limit(argv[++i], *field, field)) {
        fputs("invalid resource limit\n", stderr);
        return 2;
      }
    } else if (!strcmp(argv[i], "--profile") ||
               !strcmp(argv[i], "--profile-pc")) {
      profiling = 1;
      detail = !strcmp(argv[i], "--profile-pc");
    } else if (!host_option(argv, &i, &options)) {
      fputs(usage, stderr);
      return 2;
    }
  }
  if (realtime && (!options.profile || verify || inspect || profiling)) {
    fputs("--real-time requires a simulator run\n", stderr);
    return 2;
  }
  if (snapshot && (!options.profile || verify || inspect ||
                   !strcmp(snapshot, argv[argc - 1]) ||
                   (options.trace && !strcmp(snapshot, options.trace)) ||
                   (capture && !strcmp(snapshot, capture)))) {
    fputs("snapshot requires a board run and a separate file\n", stderr);
    return 2;
  }
  if (capture && (!options.with_oled || inspect || verify ||
                  !strcmp(capture, argv[argc - 1]) ||
                  (options.trace && !strcmp(capture, options.trace)))) {
    fputs(
        "capture needs a running OLED simulation and a separate output path\n",
        stderr);
    return 2;
  }
  if ((options.files && options.profile) || (budget && (profiling || inspect || verify)) || (verify && profiling) ||
      (inspect && profiling) ||
      (!bundled && (i != argc - 1 || argv[i][0] == '-')) ||
      ((options.uart_console || options.with_sensor || options.with_tmp102 ||
        options.with_oled || options.trace) &&
       !options.profile)) {
    fputs(usage, stderr);
    return 2;
  }
  host = hosted_init(&sim, &vm, &options, stdin);
  if (options.profile && !host) {
    fputs("invalid simulator board mapping\n", stderr);
    return 125;
  }
  f = bundled ? runner_file(argv[0]) : fopen(argv[i], "rb");
  if (!f) {
    perror(bundled ? argv[0] : argv[i]);
    return 125;
  }
  if (bundled) {
    if (!embedded_offset(f, &n, &expected)) {
      fclose(f);
      fputs(usage, stderr);
      return 2;
    }
    require_hash = 1;
  } else if (fseek(f, 0, SEEK_END) || (n = ftell(f)) < 16 ||
             (unsigned long)n > 20UL + MEMORY + 16UL * MAX_CODE ||
             fseek(f, 0, SEEK_SET)) {
    fprintf(stderr, "cvm: invalid image size\n");
    fclose(f);
    return 125;
  }
  image = malloc((size_t)n);
  if (!image || fread(image, 1, (size_t)n, f) != (size_t)n) {
    fprintf(stderr, "cvm: cannot load image\n");
    fclose(f);
    free(image);
    return 125;
  }
  fclose(f);
  if (pack) {
    int ok;
#ifdef _WIN32
    if (_setmode(_fileno(stdout), _O_BINARY) == -1) {
      free(image);
      return 125;
    }
#endif
    ok = pack_image(argv[0], image, (size_t)n);
    free(image);
    return ok ? 0 : 125;
  }
  if (require_hash && expected != cvm_checksum(image, (size_t)n)) {
    fputs("image checksum mismatch\n", stderr);
    free(image);
    return 125;
  }
  if (capture && !(sim.capture = fopen(capture, "wb"))) {
    perror(capture);
    free(image);
    return 125;
  }
  if (realtime) {
    sim.before_delay = pace_delay;
    sim.live_snapshot = snapshot;
  }
  if (verify || budget) {
    CvmState session;
    cvm_start_host(&session, &vm, image, (size_t)n, host);
    if (verify) {
      Word service = 0;
      err = cvm_verify_service(&session, &service);
      if (err && !strcmp(err, "unbound native function")) {
        const char *name = service == CVM_GPIO_GET ? "CVM_GPIO_GET" :
                           service == CVM_GPIO_TOGGLE ? "CVM_GPIO_TOGGLE" :
                           "native service";
        fprintf(stderr, "%s lacks %s (%lu). Check target services or "
                "discard unused sections with --gc-sections.\n",
                options.profile ? options.profile->name : "vm", name,
                (unsigned long)service);
      }
      if (!err && inspect)
        err = resources(&vm, image, (size_t)n, host);
    } else {
      CvmStatus status = cvm_slice(&session, budget, NULL);
      err =
          status == CVM_READY ? "instruction budget exhausted" : session.error;
      if (err)
        fprintf(stderr, "fault pc %lu depth %lu\n", (unsigned long)session.pc,
                (unsigned long)session.depth);
    }
  } else if (inspect)
    err = resources(&vm, image, (size_t)n, host);
  else if (profiling) {
    if (detail) {
      /* Allocate one counter per instruction, excluding data and wide operands.
       */
      Word count = (Word)image[12] | ((Word)image[13] << 8) |
                   ((Word)image[14] << 16) | ((Word)image[15] << 24);
      profile.pc_capacity =
          count && count <= MAX_CODE && count <= (Word)n / 4 ? count : 1;
      profile.pc_counts = calloc(profile.pc_capacity, sizeof(unsigned long));
      if (!profile.pc_counts) {
        free(image);
        fprintf(stderr, "cvm: cannot allocate profile\n");
        return 125;
      }
    }
    err = cvm_run_profile_host(&vm, image, (size_t)n, &profile, host);
    report(&profile);
    free(profile.pc_counts);
  } else
    err = cvm_run_host(&vm, image, (size_t)n, host);
  if (snapshot && !err)
    err = write_snapshot(&sim, snapshot);
  hosted_close(&sim);
  if (capture) {
    int ok = !err && sim_frame(&sim, sim.capture);
    if ((fclose(sim.capture) || !ok) && !err)
      err = "cannot write display capture";
  }
  free(image);
  if (err) {
    fprintf(stderr, "cvm: %s\n", err);
    return 125;
  }
  return (int)(vm.result & 255);
}
