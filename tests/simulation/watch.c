#include <hal/i2c.h>
unsigned char sample[2];
int main(void) {
  unsigned int rc = i2c_receive(0x4c, 0, sample, 2);
  return i2c_status(rc) != CVM_I2C_REJECTED || sample[0] != 23;
}
