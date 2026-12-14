#include <cvm_devices.h>

int main(void) {
  volatile unsigned int *port = (volatile unsigned int *)CVM_GPIO_OUTPUT;
  *port = 32;
  *port |= 1;
  return *port != 33;
}
