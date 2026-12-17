#include <stdio.h>
int main(void) {
  return fopen("blocked", "w") != NULL || tmpfile() != NULL ||
         !remove("blocked") || !rename("blocked", "other");
}
