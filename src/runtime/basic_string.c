/** @file Bounded CVM BASIC string operations. */
#include <string.h>
/** Copy two strings to a fresh temporary, truncating at 255 bytes. */
char *cvm_b_join(char *dest, const char *left, const char *right) {
  int i = 0;
  while (*left && i < 255)
    dest[i++] = *left++;
  while (*right && i < 255)
    dest[i++] = *right++;
  dest[i] = 0;
  return dest;
}
