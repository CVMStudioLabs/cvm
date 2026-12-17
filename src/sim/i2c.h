/** @file
 * @brief Instance-local models for the HAL's byte-register I2C bus.
 */
#ifndef CVM_SIM_I2C_H
#define CVM_SIM_I2C_H
#include "../hal/hal.h"

/** SDK release of the linked library. */
const char *cvm_sim_version(void);

/** Callbacks return zero for success. Omit unsupported operations.
 * Reads may have side effects. Reset restores the configured initial state.
 */
typedef struct {
  const char *name;
  void *context;
  int (*read)(void *context, unsigned char reg, unsigned char *value);
  int (*write)(void *context, unsigned char reg, unsigned char value);
  void (*reset)(void *context);
} CvmSimDevice;

/** Named controls can be inspected without reading device registers. */
typedef struct {
  const char *name, *unit;
  int minimum, maximum, value;
} CvmSimControl;

typedef struct {
  unsigned char offline, timeout;
  CvmI2cTransfer transfer;
  const CvmSimControl *controls;
  unsigned count;
  int (*get)(void *, unsigned);
  int (*set)(void *, unsigned, int);
} CvmSimOptions;

/** A single bus. Keep it at a stable address while the HAL uses driver. */
typedef struct {
  CvmI2c driver;
  const CvmSimDevice *devices[128];
  CvmSimOptions options[128];
} CvmSimBus;

/** Initialize an empty bus before binding its driver with cvm_hal_i2c. */
void cvm_sim_bus_init(CvmSimBus *bus);
/** Borrow a descriptor, its name and context until detach. Return -1 for
 * invalid descriptors, reserved addresses or collisions. No implicit reset.
 */
int cvm_sim_attach(CvmSimBus *bus, Word address, const CvmSimDevice *device);
/** Return the attached model, or NULL. Never calls the device's read hook. */
const CvmSimDevice *cvm_sim_find(const CvmSimBus *bus, Word address);
/** Remove a mapping while stopped. Return -1 if absent. */
int cvm_sim_detach(CvmSimBus *bus, Word address);
/** Reset attached models in address order. Preserve mappings. */
void cvm_sim_bus_reset(CvmSimBus *bus);
/** Query by zero-based index. Returns -1 past the last control. */
int cvm_sim_control(const CvmSimBus *bus, Word address, unsigned index,
                    CvmSimControl *out);
int cvm_sim_set(CvmSimBus *bus, Word address, const char *name, int value);
unsigned cvm_sim_transfer(void *context, int sending, Word address, Word reg,
                          unsigned char *data, Word count, Word *done);
#endif
