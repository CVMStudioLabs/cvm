#include <cvm_devices.h>
int main(void) {
  *(volatile unsigned int *)CVM_GPIO_INPUT = 1;
  return 0;
}
