/* Faults must preserve the caller's previous valid reading. */
#include <hal/i2c.h>
#include <sensors/tmp102.h>

int main(void) {
  int value = 1234;
  int status = tmp102_sample(&value);
  if (value != 1234)
    return 1;
  if (status == CVM_I2C_TIMEOUT)
    return 2;
  if (status == CVM_I2C_ABSENT)
    return 3;
  return 4;
}
