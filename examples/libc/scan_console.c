#include <stdio.h>
int main(void) {
  int n;
  if (scanf("%d", &n) != 1 || n != -123 || fgetc(stdin) != ',') return 1;
  return scanf("%d", &n) != EOF;
}
