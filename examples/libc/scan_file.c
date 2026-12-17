#include <stdio.h>
int main(void) {
  FILE *f = tmpfile();
  unsigned value;
  if (!f || fprintf(f, "0x%X", 254) != 4) return 1;
  rewind(f);
  if (fscanf(f, "%x", &value) != 1 || value != 254) return 2;
  return fclose(f);
}
