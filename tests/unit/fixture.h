#ifndef FIXTURE_H
#define FIXTURE_H
#include "debug.h"
#include "isa.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Small, independent CVM1 encoder. Use an odd address to exercise byte reads.
 */
static unsigned char storage[1025], memory[64];
static unsigned char *image = storage + 1;
static Word regs[16], pc;
static Frame frames[3];
static Cvm vm;
static const CvmHost *bindings;
static int stepping;
static void put_word(unsigned char *p, Word x) {
  int i;
  for (i = 0; i < 4; ++i) {
    p[i] = (unsigned char)x;
    x >>= 8;
  }
}
static void emit(Word op, Word a, Word b, Word c) {
  unsigned char *p;
  if (pc >= 62)
    abort();
  p = image + 32 + 16 * pc++;
  put_word(p, op);
  put_word(p + 4, a);
  put_word(p + 8, b);
  put_word(p + 12, c);
  put_word(image + 12, pc);
}
static void reset(void) {
  memset(storage, 0, sizeof storage);
  memset(memory, 0xa5, sizeof memory);
  memset(regs, 0xa5, sizeof regs);
  memcpy(image, "CVM1", 4);
  put_word(image + 4, 1);
  put_word(image + 8, 16);
  pc = 0;
  emit(JMP, 0, 0, 0);
  bindings = NULL;
  vm.memory = memory;
  vm.memory_size = 64;
  vm.regs = regs;
  vm.register_count = 16;
  vm.frames = frames;
  vm.frame_count = 3;
  vm.input = NULL;
  vm.output = NULL;
  vm.context = NULL;
  vm.result = 0xdeadbeefU;
}
static int expect(size_t len, const char *trap, Word result) {
  const char *actual;
  if (stepping) {
    CvmState state;
    int remaining = 10000;
    if (bindings)
      cvm_start_host(&state, &vm, image, len, bindings);
    else
      cvm_start(&state, &vm, image, len);
    while (state.status == CVM_READY && remaining--)
      cvm_step(&state);
    if (state.status == CVM_READY) {
      fprintf(stderr, "step limit reached\n");
      return 1;
    }
    actual = state.error;
    if (cvm_step(&state) != (actual ? CVM_TRAPPED : CVM_HALTED))
      return 1;
  } else
    actual = bindings ? cvm_run_host(&vm, image, len, bindings)
                      : cvm_run(&vm, image, len);
  if (actual || trap) {
    if (trap && actual && strcmp(trap, actual) == 0)
      return 0;
    fprintf(stderr, "expected %s, got %s\n", trap ? trap : "success",
            actual ? actual : "success");
    return 1;
  }
  if (vm.result == result)
    return 0;
  fprintf(stderr, "expected 0x%08lx, got 0x%08lx\n", (unsigned long)result,
          (unsigned long)vm.result);
  return 1;
}
#define LENGTH (32u + pc * 16u)
#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond);               \
      return 1;                                                                \
    }                                                                          \
  } while (0)
#define RESULT(x) CHECK(expect(LENGTH, NULL, (Word)(x)) == 0)
#define TRAP(s) CHECK(expect(LENGTH, s, 0) == 0)
#define ENTER4() emit(ENTER, 4, 0, 0)
#define IMM_R(r, v) emit(IMM, r, (Word)(v), 0)
#define RET_R(r) emit(RET, r, 0, 0)
#define CASE(name) static int name(void)
#endif
