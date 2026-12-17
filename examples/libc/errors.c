#include <stdio.h>
#include <errno.h>
int main(void) {
  if (fopen("unavailable", "r") || errno != EIO) return 1;
  perror("input");
  return 0;
}
