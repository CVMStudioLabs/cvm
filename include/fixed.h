/** @file
 * @brief Signed 32-bit binary fixed point for the CVM guest.
 */
#ifndef CVM_FIXED_H
#define CVM_FIXED_H
#include <stddef.h>
typedef int fixed_t;

#ifdef FIXED_FRAC_BITS
#define CVM_CUSTOM_FIXED_SCALE 1
#else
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

fixed_t fx_add(fixed_t a, fixed_t b);
fixed_t fx_sub(fixed_t a, fixed_t b);
fixed_t fx_neg(fixed_t x);
fixed_t fx_abs(fixed_t x);
fixed_t fx_mod(fixed_t a, fixed_t b);
fixed_t fx_rescale(fixed_t x, int from, int to);
fixed_t fx_mul_q(fixed_t a, fixed_t b, int bits);
fixed_t fx_div_q(fixed_t a, fixed_t b, int bits);
fixed_t fx_from_int_q(int x, int bits);
int fx_to_int_q(fixed_t x, int bits);
fixed_t fx_round_q(fixed_t x, int bits);
fixed_t fx_floor_q(fixed_t x, int bits);
fixed_t fx_ceil_q(fixed_t x, int bits);
#ifdef CVM_CUSTOM_FIXED_SCALE
static fixed_t fx_mul(fixed_t a, fixed_t b) {
  return fx_mul_q(a, b, FIXED_FRAC_BITS);
}
static fixed_t fx_div(fixed_t a, fixed_t b) {
  return fx_div_q(a, b, FIXED_FRAC_BITS);
}
static fixed_t fx_from_int(int x) { return fx_from_int_q(x, FIXED_FRAC_BITS); }
static int fx_to_int(fixed_t x) { return fx_to_int_q(x, FIXED_FRAC_BITS); }
static fixed_t fx_round(fixed_t x) { return fx_round_q(x, FIXED_FRAC_BITS); }
static fixed_t fx_floor(fixed_t x) { return fx_floor_q(x, FIXED_FRAC_BITS); }
static fixed_t fx_ceil(fixed_t x) { return fx_ceil_q(x, FIXED_FRAC_BITS); }
#else
fixed_t fx_mul(fixed_t a, fixed_t b);
fixed_t fx_div(fixed_t a, fixed_t b);
fixed_t fx_from_int(int x);
int fx_to_int(fixed_t x);
fixed_t fx_round(fixed_t x);
fixed_t fx_floor(fixed_t x);
fixed_t fx_ceil(fixed_t x);
#endif
#endif
