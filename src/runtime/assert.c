#include <cvm_devices.h>
#include <stdio.h>
#include <stdlib.h>
void abort(void) { __cvm_native(CVM_EXIT, EXIT_FAILURE); }
void __cvm_assert(int value) {
  if (!value) {
    fputs("Assertion failed\n", stderr);
    abort();
  }
}
