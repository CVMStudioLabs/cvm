#include <stdio.h>
int main(void) {
  int a, b, c, n;
  short d;
  char next;
  if (sscanf(" -0x2a 077 9 -123!", "%i %i %*u %hd%n%c", &a, &b, &d, &n, &next) != 4)
    return 1;
  if (a != -42 || b != 63 || d != -123 || n != 17 || next != '!') return 2;
  if (sscanf("", "%d", &c) != EOF || sscanf("x", "%i", &c) != 0) return 3;
  return sscanf("99", "%1d%1d", &a, &b) != 2 || a != 9 || b != 9;
}
