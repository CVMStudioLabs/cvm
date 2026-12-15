#include <hal/i2c.h>
int main(void) {
  unsigned char b = 17;
  if (i2c_receive(0x41, 7, &b, 1) != CVM_I2C_ABSENT)
    return 1;
  if (i2c_receive(0x4c, 0, &b, 1) != CVM_I2C_TIMEOUT)
    return 2;
  return b != 17;
}
