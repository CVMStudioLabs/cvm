#ifndef CVM_BUNDLE_H
#define CVM_BUNDLE_H
#include <stdio.h>
#include <string.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#endif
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
  long end = 0;
#ifdef __APPLE__
  /* A signed Studio export ends with the native signature. Legacy CLI
     bundles still put their trailer at EOF. Inspect only our loaded image. */
  const struct mach_header *header = _dyld_get_image_header(0);
  if (header && header->magic == MH_MAGIC_64) {
    const char *cmd = (const char *)header + sizeof(struct mach_header_64);
    unsigned int i;
    for (i = 0; i < header->ncmds; ++i) {
      const struct load_command *load = (const struct load_command *)cmd;
      if (load->cmd == LC_CODE_SIGNATURE) {
        end = (long)((const struct linkedit_data_command *)cmd)->dataoff;
        break;
      }
      cmd += load->cmdsize;
    }
  }
#endif
  if (fseek(f, -TRAILER_BYTES, SEEK_END) ||
      fread(trailer, 1, TRAILER_BYTES, f) != TRAILER_BYTES)
    return 0;
  if (end && memcmp(trailer, "CVMAPP01", 8) &&
      (fseek(f, end - TRAILER_BYTES, SEEK_SET) ||
       fread(trailer, 1, TRAILER_BYTES, f) != TRAILER_BYTES))
    return 0;
  trailer[TRAILER_BYTES] = 0;
  if (sscanf(trailer, "CVMAPP01%8lx%8lx", &n, &hash) != 2 || n < 16 ||
      n > 20UL + MEMORY + 16UL * MAX_CODE)
    return 0;
  *length = (long)n;
  *checksum = (Word)hash;
  return fseek(f, -TRAILER_BYTES - *length, SEEK_CUR) == 0;
}
#endif
