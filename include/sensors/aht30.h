/** @file AHT30 temperature and relative humidity on I2C address 0x38. */
#ifndef CVM_AHT30_H
#define CVM_AHT30_H
#include <cvm_devices.h>
#define AHT30_CRC_ERROR 6
/** Read tenths of a degree Celsius and tenths of a percent RH.
 * Wait at least 100 ms after power-up before the first sample.
 * Returns CVM_I2C_OK, an I2C error or AHT30_CRC_ERROR.
 * Both outputs remain unchanged on failure. */
int aht30_sample(int *temperature, int *humidity);
#endif
