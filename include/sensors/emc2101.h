/** @file
 * @brief Guest API for the EMC2101 internal temperature channel.
 */
#ifndef CVM_SENSOR_EMC2101_H
#define CVM_SENSOR_EMC2101_H
/** Return one for a recognized product ID. A bus failure traps in the HAL. */
int emc2101_identify(void);
/** Read signed whole degrees Celsius from the internal sensor. */
int emc2101_temperature(void);
/** Return a recoverable bus status. Leave degrees unchanged on failure. */
int emc2101_sample(int *degrees);
#endif
