/** @file
 * @brief Standard streams, sticky status flags and one byte of pushback.
 */
#include <cvm_stream.h>
#include <stdio.h>
#include <errno.h>

FILE __cvm_in = {0, 0, 0, EOF};
FILE __cvm_out = {1, 0, 0, EOF};
FILE __cvm_err = {2, 0, 0, EOF};

void clearerr(FILE *f) {
  f->error = f->end = 0;
  if (f->handle >= 3)
    __cvm_native(CVM_FILE, CVM_CLEAR, f->handle, 0, 0);
}
int feof(FILE *f) { return f->end; }
int ferror(FILE *f) { return f->error; }

static int failed(FILE *f) {
  errno = EIO;
  f->error = 1;
  return EOF;
}

int fflush(FILE *f) {
  int handle = -1;
  if (f)
    handle = f->handle;
  if (__cvm_native(CVM_FILE, CVM_FLUSH, handle, 0, 0)) {
    errno = EIO;
    if (f)
      f->error = 1;
    return EOF;
  }
  return 0;
}

int fgetc(FILE *f) {
  int c;
  if (f->pushed != EOF) {
    c = f->pushed;
    f->pushed = EOF;
    return c;
  }
  if (f->end)
    return EOF;
  if (f == stdin)
    c = getchar();
  else if (f->handle >= 3) {
    c = __cvm_native(CVM_FILE, CVM_GETC, f->handle, 0, 0);
    if (c == -2)
      return failed(f);
  } else
    return failed(f);
  if (c == EOF)
    f->end = 1;
  return c;
}

int getc(FILE *f) { return fgetc(f); }

int ungetc(int c, FILE *f) {
  if (c == EOF || f->pushed != EOF)
    return EOF;
  f->end = 0;
  f->pushed = (unsigned char)c;
  return f->pushed;
}

int fputc(int c, FILE *f) {
  int result;
  if (f == stdout)
    result = putchar(c);
  else
    result = __cvm_native(CVM_FILE, CVM_PUTC, f->handle, c, 0);
  if (result == EOF)
    return failed(f);
  return result;
}

int putc(int c, FILE *f) { return fputc(c, f); }

char *fgets(char *s, int size, FILE *f) {
  int n = 0, c;
  if (size <= 0)
    return NULL;
  while (n < size - 1) {
    c = fgetc(f);
    if (c == EOF) {
      if (!n || ferror(f))
        return NULL;
      break;
    }
    s[n++] = c;
    if (c == '\n')
      break;
  }
  s[n] = 0;
  return s;
}

int fputs(const char *s, FILE *f) {
  while (*s)
    if (fputc(*s++, f) == EOF)
      return EOF;
  return 0;
}

size_t fread(void *dest, size_t size, size_t count, FILE *f) {
  unsigned char *p = dest;
  size_t i, j;
  int c;
  if (!size)
    return 0;
  for (i = 0; i < count; i++)
    for (j = 0; j < size; j++) {
      c = fgetc(f);
      if (c == EOF)
        return i;
      *p++ = c;
    }
  return count;
}

size_t fwrite(const void *src, size_t size, size_t count, FILE *f) {
  const unsigned char *p = src;
  size_t i, j;
  if (!size)
    return 0;
  for (i = 0; i < count; i++)
    for (j = 0; j < size; j++)
      if (fputc(*p++, f) == EOF)
        return i;
  return count;
}
