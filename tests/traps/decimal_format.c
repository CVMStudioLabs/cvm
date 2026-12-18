#include <cvm_devices.h>
int main(void) {
  double x = 1;
  char text[400];
  return __cvm_native(CVM_DECIMAL_OP, 'n', &x, text, 2, 0);
}
