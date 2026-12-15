/** @file
 * @brief Freestanding string primitives for guest tools. */
#include <string.h>
size_t strlen(const char *s) {
  const char *p = s;
  while (*p)
    p++;
  return p - s;
}
int strncmp(const char *a, const char *b, size_t n) {
  while (n) {
    int delta = (unsigned char)*a - (unsigned char)*b;
    if (delta || !*a)
      return delta;
    a++;
    b++;
    n--;
  }
  return 0;
}
int strcmp(const char *a, const char *b) { return strncmp(a, b, (size_t)-1); }
char *strchr(const char *s, int ch) {
  while (*s && *s != (char)ch)
    s++;
  if (*s == (char)ch)
    return (char *)s;
  return NULL;
}
char *strstr(const char *s, const char *needle) {
  size_t len = strlen(needle);
  if (!len)
    return (char *)s;
  while (*s) {
    if (!strncmp(s, needle, len))
      return (char *)s;
    s++;
  }
  return NULL;
}
void *memcpy(void *dest, const void *source, size_t n) {
  unsigned char *d = dest;
  const unsigned char *s = source;
  while (n) {
    *d++ = *s++;
    n--;
  }
  return dest;
}
