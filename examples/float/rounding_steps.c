#include <math.h>
static double a = 1 / 2;
static double b = 16777216.0f + 1.0f;
static double c = -1u;
static double d = (float)16777217;
static double limit = HUGE_VAL;
static int choose(int flag) { return flag ? 16777217 : 0.0f; }
int main(void) {
  int failed = 0;
  if (a != 0.)
    failed |= 1;
  if (b != 16777216.)
    failed |= 2;
  if (c != 4294967295.)
    failed |= 4;
  if (choose(1) != 16777216)
    failed |= 8;
  if (d != 16777216. || limit != HUGE_VAL)
    failed |= 16;
  return failed;
}
