/** @file
 * @brief Read-only EMC2101 product ID and internal temperature model.
 */
#ifndef CVM_SIM_EMC2101_H
#define CVM_SIM_EMC2101_H
#include "i2c.h"

typedef struct {
  CvmSimDevice device;
  int initial, celsius;
} CvmSimEmc2101;

/** Initialize a model before attachment. Accept -64 through 127 degrees. */
int cvm_sim_emc2101_init(CvmSimEmc2101 *sensor, int celsius);
/** Change the next sample while paused. Reset restores the initial sample. */
int cvm_sim_emc2101_set(CvmSimEmc2101 *sensor, int celsius);
int cvm_sim_emc2101_attach(CvmSimBus *bus, CvmSimEmc2101 *sensor);
#endif
