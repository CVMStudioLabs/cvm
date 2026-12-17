#include <stdlib.h>
#include <string.h>
int main(void) {
  char *s = malloc(6);
  int *other = calloc(3, sizeof(int));
  if (!s || !other || other[0] || other[2]) return 1;
  memcpy(s, "hello", 6);
  other[0] = 7;
  s = realloc(s, 100);
  if (!s || strcmp(s, "hello") || other[0] != 7) return 2;
  free(other);
  s = realloc(s, 6);
  if (!s || strcmp(s, "hello")) return 3;
  free(s);
  free(NULL);
  return 0;
}
