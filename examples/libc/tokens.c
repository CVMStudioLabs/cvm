#include <string.h>
int main(void) {
  char s[24];
  char key[24];
  strcpy(s, "one");
  strcat(s, ",two");
  strncat(s, ",three", 3);
  if (strxfrm(key, s, sizeof key) != 10 || strcoll(key, "one,two,th")) return 1;
  if (strrchr(s, ',') != s + 7 || strpbrk(s, ",.") != s + 3) return 2;
  if (strcmp(strtok(s, ","), "one") || strcmp(strtok(NULL, ","), "two")) return 3;
  return strcmp(strtok(NULL, ","), "th") || strtok(NULL, ",") != NULL;
}
