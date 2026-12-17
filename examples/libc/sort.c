#include <stdlib.h>
static int compare(const void *a, const void *b) {
  return *(const int *)a - *(const int *)b;
}
int main(void) {
  int v[7] = {3, 0, 9, 2, 3, 1, -4};
  int key = 2, i;
  qsort(v, 7, sizeof(int), compare);
  for (i = 1; i < 7; i++)
    if (v[i - 1] > v[i]) return 1;
  if (bsearch(&key, v, 7, sizeof(int), compare) != &v[3]) return 2;
  key = 10;
  return bsearch(&key, v, 7, sizeof(int), compare) != NULL;
}
