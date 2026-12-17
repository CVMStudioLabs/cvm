#include <stdio.h>
#include <errno.h>
#include <string.h>

void perror(const char *label) {
  int code = errno;
  if (label && *label) {
    fputs(label, stderr);
    fputs(": ", stderr);
  }
  fputs(strerror(code), stderr);
  fputc('\n', stderr);
}
