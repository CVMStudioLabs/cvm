#include <hal/board.h>
#include <hal/i2c.h>

int main(void) {
  unsigned char bytes[3] = {12, 34, 56};
  unsigned int rc;
  if (!hal_available(CVM_I2C_RECEIVE, CVM_DEFAULT_DEVICE))
    return 1;
  rc = i2c_send(0x50, 253, bytes, 3);
  if (i2c_status(rc) || i2c_count(rc) != 3)
    return 2;
  bytes[0] = bytes[1] = bytes[2] = 0;
  rc = i2c_receive(0x50, 253, bytes, 3);
  return i2c_status(rc) || i2c_count(rc) != 3 || bytes[0] != 12 ||
         bytes[1] != 34 || bytes[2] != 56;
}
