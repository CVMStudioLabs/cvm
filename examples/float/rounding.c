#include <math.h>
int main(void) {
  if (floor(-1.125) != -2 || ceil(-1.125) != -1)
    return 1;
  return fmod(-8.5, 3) != -2.5 || fabsf(-.25f) != .25f;
}
