/** @file
 * @brief Signed 32-bit binary fixed point for the CVM guest.
 */
#ifndef CVM_FIXED_H
#define CVM_FIXED_H
#include <stddef.h>
typedef int fixed_t;

#ifndef FIXED_FRAC_BITS
#define FIXED_FRAC_BITS 16
#endif

#define FX_SATURATE 0
#define FX_CHECKED 1
#define FX_WRAP 2
#define FX_OVERFLOW 1
#define FX_DIVZERO 2
#define FX_DOMAIN 4
#define FX_INVALID 8
#define FX_BUFFER 16

/** Mode and sticky flags belong to the current guest instance. */
int fx_set_mode(int mode);
int fx_mode(void);
int fx_status(void);
void fx_clear(void);
int fx_valid_q(int bits);
#endif
