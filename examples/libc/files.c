#include <stdio.h>
#include <string.h>
int main(void) {
  FILE *f = fopen("sample.txt", "w");
  char buf[32];
  if (!f || fprintf(f, "value=%d\n", 37) != 9 || fclose(f)) return 1;
  if (rename("sample.txt", "result.txt")) return 2;
  f = fopen("result.txt", "a");
  if (!f || fputs("done\n", f) == EOF) return 3;
  if (!freopen("result.txt", "r", f)) return 4;
  if (!fgets(buf, sizeof buf, f) || strcmp(buf, "value=37\n")) return 5;
  if (!fgets(buf, sizeof buf, f) || strcmp(buf, "done\n")) return 6;
  return fclose(f) || remove("result.txt");
}
