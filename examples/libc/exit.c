#include <stdlib.h>
static void stop(void) { exit(42); }
int main(void) {
  stop();
  return 1;
}
