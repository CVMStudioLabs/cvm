/** @file
 * @brief TMP102 temperature register model in normal conversion mode.
 */
#ifndef CVM_SIM_TMP102_H
#define CVM_SIM_TMP102_H
#include "i2c.h"

typedef struct {
  CvmSimDevice device;
  int initial, sixteenths;
} CvmSimTmp102;

/** Attach at 0x48 with an initial sample from -640 to 2000 (1/16 C). */
int cvm_sim_tmp102_attach(CvmSimBus *bus, CvmSimTmp102 *sensor, int initial);
#endif
