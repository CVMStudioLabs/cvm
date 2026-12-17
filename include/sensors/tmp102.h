/** @file
 * @brief TMP102 normal-mode temperature readings at I2C address 0x48.
 */
#ifndef CVM_SENSOR_TMP102_H
#define CVM_SENSOR_TMP102_H

/** Read the signed sample in sixteenths of a degree Celsius.
 * Return a CVM_I2C status and leave the output untouched on failure.
 */
int tmp102_sample(int *sixteenths);
#endif
