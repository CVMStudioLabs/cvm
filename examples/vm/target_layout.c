#include <limits.h>
#include <stddef.h>
struct S {
  char c;
  int n;
};
int main(void) {
  size_t offset = offsetof(struct S, n);
  return offset + (UINT_MAX > INT_MAX) + CHAR_BIT;
}
