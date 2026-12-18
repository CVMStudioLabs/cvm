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
fixed_t fx_from_string_q(const char *s, int bits);
int fx_to_string_q(fixed_t x, char *s, size_t size, int places, int bits);
int fx_print_q(fixed_t x, int places, int bits);
#ifdef CVM_CUSTOM_FIXED_SCALE
static fixed_t fx_from_string(const char *s) {
  return fx_from_string_q(s, FIXED_FRAC_BITS);
}
static int fx_to_string(fixed_t x, char *s, size_t size, int places) {
  return fx_to_string_q(x, s, size, places, FIXED_FRAC_BITS);
}
static int fx_print(fixed_t x, int places) {
  return fx_print_q(x, places, FIXED_FRAC_BITS);
}
#else
fixed_t fx_from_string(const char *s);
int fx_to_string(fixed_t x, char *s, size_t size, int places);
int fx_print(fixed_t x, int places);
#endif
fixed_t fx_sqrt_q(fixed_t x, int bits);
#ifdef CVM_CUSTOM_FIXED_SCALE
static fixed_t fx_sqrt(fixed_t x) { return fx_sqrt_q(x, FIXED_FRAC_BITS); }
#else
fixed_t fx_sqrt(fixed_t x);
#endif
fixed_t fx_exp_q(fixed_t x, int bits);
fixed_t fx_log_q(fixed_t x, int bits);
fixed_t fx_log10_q(fixed_t x, int bits);
fixed_t fx_pow_q(fixed_t x, fixed_t y, int bits);
#ifdef CVM_CUSTOM_FIXED_SCALE
static fixed_t fx_exp(fixed_t x) { return fx_exp_q(x, FIXED_FRAC_BITS); }
static fixed_t fx_log(fixed_t x) { return fx_log_q(x, FIXED_FRAC_BITS); }
static fixed_t fx_log10(fixed_t x) { return fx_log10_q(x, FIXED_FRAC_BITS); }
static fixed_t fx_pow(fixed_t x, fixed_t y) {
  return fx_pow_q(x, y, FIXED_FRAC_BITS);
}
#else
fixed_t fx_exp(fixed_t x);
fixed_t fx_log(fixed_t x);
fixed_t fx_log10(fixed_t x);
fixed_t fx_pow(fixed_t x, fixed_t y);
#endif
fixed_t fx_sin_q(fixed_t angle, int bits);
fixed_t fx_cos_q(fixed_t angle, int bits);
fixed_t fx_tan_q(fixed_t angle, int bits);
fixed_t fx_atan_q(fixed_t x, int bits);
fixed_t fx_atan2_q(fixed_t y, fixed_t x, int bits);
#ifdef CVM_CUSTOM_FIXED_SCALE
static fixed_t fx_sin(fixed_t angle) {
  return fx_sin_q(angle, FIXED_FRAC_BITS);
}
static fixed_t fx_cos(fixed_t angle) {
  return fx_cos_q(angle, FIXED_FRAC_BITS);
}
static fixed_t fx_tan(fixed_t angle) {
  return fx_tan_q(angle, FIXED_FRAC_BITS);
}
static fixed_t fx_atan(fixed_t x) { return fx_atan_q(x, FIXED_FRAC_BITS); }
static fixed_t fx_atan2(fixed_t y, fixed_t x) {
  return fx_atan2_q(y, x, FIXED_FRAC_BITS);
}
#else
fixed_t fx_sin(fixed_t angle);
fixed_t fx_cos(fixed_t angle);
fixed_t fx_tan(fixed_t angle);
fixed_t fx_atan(fixed_t x);
fixed_t fx_atan2(fixed_t y, fixed_t x);
#endif

fixed_t fx_min(fixed_t a, fixed_t b);
fixed_t fx_max(fixed_t a, fixed_t b);
fixed_t fx_clamp(fixed_t x, fixed_t low, fixed_t high);
fixed_t fx_map(fixed_t x, fixed_t a, fixed_t b, fixed_t low, fixed_t high);
fixed_t fx_hypot(fixed_t x, fixed_t y);
fixed_t fx_lerp_q(fixed_t a, fixed_t b, fixed_t t, int bits);
#ifdef CVM_CUSTOM_FIXED_SCALE
static fixed_t fx_lerp(fixed_t a, fixed_t b, fixed_t t) {
  return fx_lerp_q(a, b, t, FIXED_FRAC_BITS);
}
#else
fixed_t fx_lerp(fixed_t a, fixed_t b, fixed_t t);
#endif
#endif
