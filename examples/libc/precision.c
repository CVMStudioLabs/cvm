#include <stdio.h>
#include <string.h>
int main(void) {
  char text[50];
  sprintf(text, "%+06d|%#08X|%-*.*s|%.0d|%#.0o|%#08o", -42, 255, 4, 2, "word", 0, 0, 22);
  return strcmp(text, "-00042|0X0000FF|wo  ||0|00000026") != 0;
}
