#include <errno.h>
#include <math.h>
int main(void) {
  double x = sqrt(-1);
  if (errno != EDOM || x == x)
    return 1;
  errno = 0;
  if (exp(1000) != HUGE_VAL || errno != ERANGE)
    return 2;
  errno = 0;
  return sqrt(4) != 2 || errno != 0;
}
