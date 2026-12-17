#define NDEBUG
#include <assert.h>
static int disabled(void) {
  int n = 0;
  assert(++n);
  return n;
}
#undef NDEBUG
#include <assert.h>
int main(void) {
  assert(disabled() == 1);
  return 0;
}
