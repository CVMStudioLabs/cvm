#include <stdio.h>
#include <cvm_args.h>

int main(void) {
#ifdef CVM_ARG_0
  puts(CVM_ARG_0);
#else
  puts("No arguments");
#endif
  return 0;
}
