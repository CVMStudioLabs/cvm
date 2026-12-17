#include <string.h>
int main(void) {
  char text[10];
  strcpy(text, "abcd");
  memmove(text + 1, text, 5);
  if (strcmp(text, "aabcd")) return 1;
  memmove(text, text + 1, 5);
  if (strcmp(text, "abcd") || memchr(text, 'd', 4) != text + 3) return 2;
  memset(text, 255, 5);
  if (memcmp(text, "abcde", 5) <= 0) return 3;
  strncpy(text, "a", 5);
  return text[4] || strcmp(text, "a");
}
