/** @file
 * @brief Desktop file handles never contain host addresses.
 */
#include <cvm_stream.h>
#include <limits.h>
#include <stdio.h>
#include <errno.h>

static FILE pool[FOPEN_MAX];

static FILE *open_file(const char *path, const char *mode, int op, FILE *slot) {
  int i;
  for (i = 3; i < FOPEN_MAX; i++) {
    if (!pool[i].handle && (!slot || slot == &pool[i])) {
      if (__cvm_native(CVM_FILE, op, i, path, mode)) {
        errno = EIO;
        return NULL;
      }
      pool[i].handle = i;
      pool[i].error = pool[i].end = 0;
      pool[i].pushed = EOF;
      return &pool[i];
    }
  }
  errno = EIO;
  return NULL;
}

FILE *fopen(const char *path, const char *mode) {
  return open_file(path, mode, CVM_OPEN, NULL);
}

FILE *tmpfile(void) { return open_file(NULL, NULL, CVM_TEMP, NULL); }

int fclose(FILE *f) {
  int rc;
  if (f->handle < 3)
    return EOF;
  rc = __cvm_native(CVM_FILE, CVM_CLOSE, f->handle, 0, 0);
  f->handle = 0;
  return rc;
}

FILE *freopen(const char *path, const char *mode, FILE *f) {
  if (fclose(f))
    return NULL;
  return open_file(path, mode, CVM_OPEN, f);
}

int remove(const char *path) {
  return __cvm_native(CVM_FILE, CVM_REMOVE, 0, path, 0);
}

int rename(const char *old, const char *name) {
  return __cvm_native(CVM_FILE, CVM_RENAME, 0, old, name);
}

int fseek(FILE *f, long distance, int origin) {
  if (origin == SEEK_CUR && f->pushed != EOF) {
    if (distance == LONG_MIN)
      return -1;
    distance--;
  }
  if (__cvm_native(CVM_FILE, CVM_SEEK, f->handle, distance, origin))
    return -1;
  f->end = 0;
  f->pushed = EOF;
  return 0;
}

long ftell(FILE *f) {
  long n = __cvm_native(CVM_FILE, CVM_TELL, f->handle, 0, 0);
  if (n >= 0 && f->pushed != EOF)
    n--;
  return n;
}

void rewind(FILE *f) {
  fseek(f, 0, SEEK_SET);
  clearerr(f);
}

int fgetpos(FILE *f, fpos_t *pos) {
  *pos = ftell(f);
  return *pos < 0 ? -1 : 0;
}

int fsetpos(FILE *f, const fpos_t *pos) { return fseek(f, *pos, SEEK_SET); }

int setvbuf(FILE *f, char *buffer, int mode, size_t size) {
  return __cvm_native(CVM_FILE, CVM_BUFFER, f->handle, mode, size);
}

void setbuf(FILE *f, char *buffer) {
  setvbuf(f, buffer, buffer ? _IOFBF : _IONBF, BUFSIZ);
}
