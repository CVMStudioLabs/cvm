#include <stdlib.h>
#include <errno.h>
#include <limits.h>
int main(void) {
  int *a = malloc(100000);
  int *b = malloc(100000);
  if (!a || !b || malloc(100000) || errno != ENOMEM) return 1;
  *a = 33;
  if (realloc(a, 200000) || *a != 33 || calloc(UINT_MAX, 2)) return 2;
  free(b);
  if (realloc(a, 200000) != a || *a != 33) return 3;
  if (realloc(a, 0)) return 4;
  return !malloc(250000);
}
