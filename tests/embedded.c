/* The test build includes a byte array generated from the counter image. */
#include "cvm.h"
static const unsigned char image[] = {
#include "counter.inc"
};
static unsigned char memory[512];
static Word registers[128];
static Frame frames[8];
static int out(int ch, void *ctx) {
  const char **s = (const char **)ctx;
  if (!**s || **s != ch)
    return -1;
  ++*s;
  return ch;
}
int main(void) {
  const char *s = "counter ok\n";
  Cvm vm = {memory, 512, registers, 128, frames, 8, NULL, out, NULL, 0};
  vm.context = &s;
  if (cvm_run(&vm, image, sizeof image) || vm.result || *s)
    return 1;
  vm.register_count = 1;
  return cvm_run(&vm, image, sizeof image) == NULL;
}
