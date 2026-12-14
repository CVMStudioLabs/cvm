#include <cvm_io.h>

int main(void) {
  unsigned int start = millis();
  delay_ms(25);
  return millis() - start != 25;
}
