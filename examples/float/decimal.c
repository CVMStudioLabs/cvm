#include <errno.h>
#include <stdlib.h>
#include <time.h>
int main(void) {
  char *end;
  const char *invalid = "hello";
  if (strtod(" -2.75ms", &end) != -2.75 || *end != 'm')
    return 1;
  if (strtod(invalid, &end) || end != invalid)
    return 2;
  errno = 0;
  strtod("1e9999", &end);
  if (errno != ERANGE || *end)
    return 3;
  return atof("2.5e-1") != .25 || difftime(0, 4000000000U) != -4000000000.;
}
