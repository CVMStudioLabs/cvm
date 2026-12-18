/* C89 hosted benchmark. Keep image loading and profiling outside the timer. */
#include "hal/hal.h"
#include "profile.h"
#include "tool_version.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static unsigned char memory[MEMORY];
static Word regs[MAX_REGS];
static Frame frames[1024];
static Cvm vm = {memory, MEMORY, regs, MAX_REGS, frames,
                 1024,   NULL,   NULL, NULL,     0};
static void fail(const char *s) {
  fprintf(stderr, "cvmbench: %s\n", s);
  exit(1);
}
static void check(const char *err, Word expected) {
  if (err)
    fail(err);
  if (vm.result != expected) {
    fprintf(stderr, "expected %lu, received %lu\n", (unsigned long)expected,
            (unsigned long)vm.result);
    exit(1);
  }
}
int main(int argc, char **argv) {
  FILE *f;
  CvmProfile profile = {0};
  unsigned char *image;
  long length = 0;
  unsigned long expected;
  int i, j;
  char *end;
  double samples[9], ms;
  CvmHal hal;
  const CvmHost *host = NULL;
  int count = 5, batch = 1, k;
  clock_t start, stop;
  if (version_requested(argc, argv))
    return 0;
  if (argc == 4 && !strcmp(argv[1], "--numeric")) {
    cvm_hal_init(&hal);
    cvm_hal_fixed(&hal, &vm);
    cvm_hal_float(&hal, &vm);
    host = &hal.host;
    count = 9;
    argc--;
    argv++;
  }
  if (argc != 3)
    fail("usage: cvmbench [--numeric] image.cvm expected-word");
  errno = 0;
  expected = strtoul(argv[2], &end, 0);
  if (errno || !*argv[2] || *end || expected > 4294967295UL)
    fail("invalid expected word");
  f = fopen(argv[1], "rb");
  if (!f || fseek(f, 0, SEEK_END) || (length = ftell(f)) < 16 ||
      (unsigned long)length > 20UL + MEMORY + 16UL * MAX_CODE ||
      fseek(f, 0, SEEK_SET))
    fail("cannot read image");
  image = malloc((size_t)length);
  if (!image || fread(image, 1, (size_t)length, f) != (size_t)length)
    fail("image read failed");
  fclose(f);
  check(cvm_run_profile_host(&vm, image, (size_t)length, &profile, host),
        (Word)expected);
  check(cvm_run_host(&vm, image, (size_t)length, host), (Word)expected);
  /* Batch short numeric programs to reduce CPU timer quantization. */
  if (host)
    while (batch < 1024 && batch * (double)profile.instructions < 3500000.)
      batch++;
  for (i = 0; i < count; i++) {
    start = clock();
    for (k = 0; k < batch; k++)
      check(cvm_run_host(&vm, image, (size_t)length, host), (Word)expected);
    stop = clock();
    if (start == (clock_t)-1 || stop == (clock_t)-1 || stop < start)
      fail("CPU timer unavailable");
    ms = 1000.0 * (double)(stop - start) / CLOCKS_PER_SEC / batch;
    for (j = i; j > 0 && samples[j - 1] > ms; --j)
      samples[j] = samples[j - 1];
    samples[j] = ms;
  }
  printf("%10.3f %10ld %14lu %8lu %8lu %7lu\n", samples[count / 2], length,
         profile.instructions, (unsigned long)profile.registers,
         (unsigned long)profile.stack_bytes, (unsigned long)profile.frames);
  free(image);
  return 0;
}
