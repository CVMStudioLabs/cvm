#include <string.h>

void *memmove(void *dest, const void *src, size_t n) {
  unsigned char *d = dest;
  const unsigned char *s = src;
  if ((unsigned)d <= (unsigned)s)
    return memcpy(dest, src, n);
  while (n) {
    n--;
    d[n] = s[n];
  }
  return dest;
}

void *memset(void *dest, int c, size_t n) {
  unsigned char *p = dest;
  while (n--)
    *p++ = c;
  return dest;
}

void *memchr(const void *src, int c, size_t n) {
  const unsigned char *s = src;
  while (n--) {
    if (*s == (unsigned char)c)
      return (void *)s;
    s++;
  }
  return NULL;
}

int memcmp(const void *a, const void *b, size_t n) {
  const unsigned char *x = a;
  const unsigned char *y = b;
  while (n--) {
    int d = *x++ - *y++;
    if (d)
      return d;
  }
  return 0;
}
