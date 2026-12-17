#include <cvm_devices.h>
#include <stdlib.h>

int main(void);
typedef void (*Handler)(void);
static Handler handlers[32];
static int count;

int atexit(Handler handler) {
  if (!handler || count == 32)
    return -1;
  handlers[count++] = handler;
  return 0;
}

void exit(int status) {
  while (count)
    handlers[--count]();
  __cvm_native(CVM_EXIT, status);
}

int __cvm_start(void) {
  exit(main());
  return 0;
}
