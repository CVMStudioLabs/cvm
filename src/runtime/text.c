#include <errno.h>
#include <string.h>

char *strcpy(char *dest, const char *src) {
  return memcpy(dest, src, strlen(src) + 1);
}

char *strncpy(char *dest, const char *src, size_t n) {
  size_t i = 0;
  while (i < n && src[i]) {
    dest[i] = src[i];
    i++;
  }
  while (i < n)
    dest[i++] = 0;
  return dest;
}

char *strcat(char *dest, const char *src) {
  strcpy(dest + strlen(dest), src);
  return dest;
}

char *strncat(char *dest, const char *src, size_t n) {
  char *p = dest + strlen(dest);
  while (n-- && *src)
    *p++ = *src++;
  *p = 0;
  return dest;
}

char *strrchr(const char *s, int c) {
  const char *last = NULL;
  do {
    if (*s == (char)c)
      last = s;
  } while (*s++);
  return (char *)last;
}

size_t strspn(const char *s, const char *set) {
  size_t n = 0;
  while (s[n] && strchr(set, s[n]))
    n++;
  return n;
}

size_t strcspn(const char *s, const char *set) {
  size_t n = 0;
  while (s[n] && !strchr(set, s[n]))
    n++;
  return n;
}

char *strpbrk(const char *s, const char *set) {
  s += strcspn(s, set);
  return *s ? (char *)s : NULL;
}

char *strtok(char *s, const char *delim) {
  static char *next;
  if (!s)
    s = next;
  if (!s)
    return NULL;
  s += strspn(s, delim);
  next = s + strcspn(s, delim);
  if (*next)
    *next++ = 0;
  return *s ? s : NULL;
}

int strcoll(const char *a, const char *b) { return strcmp(a, b); }

size_t strxfrm(char *dest, const char *src, size_t n) {
  size_t len = strlen(src);
  if (n)
    memcpy(dest, src, n > len ? len + 1 : n);
  return len;
}

char *strerror(int error) {
  if (!error)
    return "Success";
  if (error == EDOM)
    return "Domain error";
  if (error == ERANGE)
    return "Result out of range";
  if (error == EINVAL)
    return "Invalid argument";
  if (error == EIO)
    return "I/O error";
  if (error == ENOMEM)
    return "Out of memory";
  return "Unknown error";
}
