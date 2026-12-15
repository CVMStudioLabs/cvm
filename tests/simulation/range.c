#include <hal/i2c.h>
int main(void) {
  unsigned char b;
  if (i2c_receive(0x50, 0, &b, 129) != CVM_I2C_RANGE)
    return 1;
  if (i2c_receive(0x50, 0, (unsigned char *)0xffffffffu, 4) != CVM_I2C_RANGE)
    return 2;
  if (i2c_send(0x50, 1, (unsigned char *)0, 1) != CVM_I2C_RANGE)
    return 3;
  return i2c_receive(0x50, 0, &b, 0) != CVM_I2C_RANGE;
}
