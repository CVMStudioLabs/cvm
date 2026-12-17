#include <stdio.h>
#include <string.h>
int main(void) {
  char name[8], value[12], unit[4];
  if (sscanf("temp=27.5, degC", "%7[a-z]=%11[^,], %3s", name, value, unit) != 3)
    return 1;
  return strcmp(name, "temp") || strcmp(value, "27.5") || strcmp(unit, "deg");
}
