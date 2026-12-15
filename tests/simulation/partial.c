#include <hal/i2c.h>

int main(void) {
  unsigned char bytes[2] = {1, 2};
  unsigned int rc;
  i2c_write(0x50, 255, 92);
  rc = i2c_receive(0x50, 255, bytes, 2);
  return i2c_status(rc) != CVM_I2C_REJECTED || i2c_count(rc) != 1 ||
         bytes[0] != 92 || bytes[1] != 2;
}
