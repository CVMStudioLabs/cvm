#include <stdio.h>
int main(void) {
  FILE *files[FOPEN_MAX];
  int i;
  if (fopen((char *)-1, "r") || fopen("bad", "q")) return 1;
  for (i = 0; i < FOPEN_MAX - 3; i++) {
    files[i] = tmpfile();
    if (!files[i]) return 2;
  }
  if (tmpfile()) return 3;
  while (i) fclose(files[--i]);
  return 0;
}
