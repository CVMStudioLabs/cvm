/** @file
 * @brief Query the SDK release of each linked guest archive.
 */
#ifndef CVM_LIBRARIES_H
#define CVM_LIBRARIES_H
#include <cvm_version.h>
const char *cvm_guest_version(void);
const char *cvm_peripherals_version(void);
#endif
