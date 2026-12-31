/** @file AHT30 one-shot measurement with bounded polling and CRC validation. */
#include <hal/i2c.h>
#include <hal/timer.h>
#include <sensors/aht30.h>

/** CRC-8 over the status byte and five measurement bytes. */
static int checksum(unsigned char *bytes) {
  int i, bit, crc = 255;
  for (i = 0; i < 6; ++i) {
    crc ^= bytes[i];
    for (bit = 0; bit < 8; ++bit)
      crc = ((crc << 1) ^ ((crc & 128) ? 0x31 : 0)) & 255;
  }
  return crc;
}

/** Trigger a conversion, wait for completion and decode both 20-bit fields. */
int aht30_sample(int *temperature, int *humidity) {
  unsigned char data[7];
  unsigned int result;
  int attempt, rh, t;
  if (!temperature || !humidity || temperature == humidity)
    return CVM_I2C_RANGE;
  data[0] = 0x33;
  data[1] = 0;
  result = i2c_send(0x38, 0xac, data, 2);
  if (i2c_status(result))
    return i2c_status(result);
  if (i2c_count(result) != 2)
    return CVM_I2C_REJECTED;
  delay_ms(85);
  for (attempt = 0; attempt < 5; ++attempt) {
    if (attempt)
      delay_ms(10);
    result = i2c_receive(0x38, 0, data, 7);
    if (i2c_status(result))
      return i2c_status(result);
    if (i2c_count(result) != 7)
      return CVM_I2C_REJECTED;
    if (!(data[0] & 128)) {
      if (checksum(data) != data[6])
        return AHT30_CRC_ERROR;
      rh = data[1] * 4096 + data[2] * 16 + data[3] / 16;
      t = (data[3] & 15) * 65536 + data[4] * 256 + data[5];
      *humidity = (rh * 1000 + 524288) / 1048576;
      *temperature = (t * 2000 + 524288) / 1048576 - 500;
      return CVM_I2C_OK;
    }
  }
  return CVM_I2C_TIMEOUT;
}
