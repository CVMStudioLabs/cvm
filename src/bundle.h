#ifndef CVM_BUNDLE_H
#define CVM_BUNDLE_H
#include <stdio.h>
#include "checksum.h"
#include "isa.h"

/* Hosted executable layout: native runner, image, "CVMAPP01", length and
   FNV-1a as two eight-digit hex numbers. No host struct crosses the boundary.
 */
#define TRAILER_BYTES 24L
static FILE *runner_file(const char *path) {
#ifdef __linux__
  FILE *self = fopen("/proc/self/exe", "rb");
  if (self)
    return self;
#endif
  return fopen(path, "rb");
}
static int pack_image(const char *path, const unsigned char *image, size_t n) {
  unsigned char block[8192];
  FILE *self = runner_file(path);
  size_t got;
  int failed;
  if (!self)
    return 0;
  while ((got = fread(block, 1, sizeof block, self)) != 0)
    if (fwrite(block, 1, got, stdout) != got)
      break;
  failed = ferror(self) || ferror(stdout);
  fclose(self);
  if (failed || fwrite(image, 1, n, stdout) != n)
    return 0;
  return printf("CVMAPP01%08lx%08lx", (unsigned long)n,
                (unsigned long)cvm_checksum(image, n)) == TRAILER_BYTES &&
         fflush(stdout) == 0;
}
static int embedded_offset(FILE *f, long *length, Word *checksum) {
  char trailer[TRAILER_BYTES + 1];
  unsigned long n, hash;
  if (fseek(f, -TRAILER_BYTES, SEEK_END) ||
      fread(trailer, 1, TRAILER_BYTES, f) != TRAILER_BYTES)
    return 0;
  trailer[TRAILER_BYTES] = 0;
  if (sscanf(trailer, "CVMAPP01%8lx%8lx", &n, &hash) != 2 || n < 16 ||
      n > 20UL + MEMORY + 16UL * MAX_CODE)
    return 0;
  *length = (long)n;
  *checksum = (Word)hash;
  return fseek(f, -TRAILER_BYTES - *length, SEEK_END) == 0;
}
#endif
