#include <stdlib.h>
#include <errno.h>
#include <limits.h>
int main(void) {
  char *end;
  if (strtol(" -0xff!", &end, 0) != -255 || *end != '!') return 1;
  if (strtoul("z", NULL, 36) != 35 || atoi(" -12") != -12 || atol("17") != 17) return 2;
  if (strtol("2147483648", NULL, 10) != LONG_MAX || errno != ERANGE) return 3;
  errno = 0;
  if (strtol("-2147483648", NULL, 0) != LONG_MIN || errno) return 4;
  if (strtoul("4294967296", NULL, 10) != ULONG_MAX || errno != ERANGE) return 5;
  return strtol(" +", &end, 0) || *end != ' ';
}
