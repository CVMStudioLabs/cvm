/** @file Text functions with one-based BASIC positions. */
#include <stdio.h>
#include <string.h>
/** Clip a slice to the source. A negative start selects the right edge. */
char *cvm_b_slice(char *out, const char *s, int start, int n) {
  int size = strlen(s), i = 0;
  if (start < 0 && n >= 0)
    start = n >= size ? 1 : size - n + 1;
  if (start > 0 && start <= size) {
    s += start - 1;
    while (i < n && i < 255 && s[i]) {
      out[i] = s[i];
      ++i;
    }
  }
  out[i] = 0;
  return out;
}
/** Return zero for a missing substring. */
int cvm_b_find(const char *s, const char *part) {
  const char *p = strstr(s, part);
  return p ? p - s + 1 : 0;
}
/** Format a signed word in decimal. */
char *cvm_b_str(char *out, int v) {
  sprintf(out, "%d", v);
  return out;
}
