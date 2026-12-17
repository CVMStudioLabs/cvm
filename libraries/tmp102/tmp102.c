#include <hal/i2c.h>
#include <sensors/tmp102.h>

int tmp102_sample(int *sixteenths) {
  unsigned char bytes[2];
  unsigned int result = i2c_receive(0x48, 0, bytes, 2);
  int raw;
  if (i2c_status(result))
    return i2c_status(result);
  if (i2c_count(result) != 2 || (bytes[1] & 1))
    return CVM_I2C_REJECTED;
  /* Normal mode puts the sign in bit 11 of a left-aligned 12-bit word. */
  raw = bytes[0] * 16 + bytes[1] / 16;
  *sixteenths = raw >= 2048 ? raw - 4096 : raw;
  return CVM_I2C_OK;
}
