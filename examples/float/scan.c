#include <stdio.h>
int main(void) {
  float a;
  double b;
  long double c;
  char tail;
  if (sscanf("-.25 1.25e+2 0 2.5x", "%f %le %*g %3Lg%c", &a, &b, &c, &tail) !=
      4)
    return 1;
  if (a != -.25f || b != 125 || c != 2.5 || tail != 'x')
    return 2;
  if (sscanf("3e-", "%f", &a) != 0)
    return 3;
  return sscanf("", "%lf", &b) != EOF;
}
