#include <cvm_devices.h>
#include <errno.h>
#include <stdlib.h>

double strtod(const char *s, char **end) {
  double result;
  int status = __cvm_native(CVM_DECIMAL_OP, 0, s, end, &result, 0);
  if (status)
    errno = status;
  return result;
}

double atof(const char *s) { return strtod(s, NULL); }
