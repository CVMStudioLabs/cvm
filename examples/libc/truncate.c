#include <stdio.h>
#include <string.h>
int main(void) {
  char text[4];
  return snprintf(NULL, 0, "%d", 1234) != 4 ||
         snprintf(text, sizeof text, "%s", "hello") != 5 ||
         strcmp(text, "hel") || snprintf(text, 1, "test") != 4 || text[0];
}
