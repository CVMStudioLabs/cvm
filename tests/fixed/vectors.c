/* Binary test adapter. Fields are little-endian words, independent of the host. */
#include <fixed.h>
#include <stdio.h>

static int word(void) {
  unsigned n = 0;
  int i;
  for (i = 0; i < 32; i += 8)
    n |= (unsigned)getchar() << i;
  return n;
}

static void send(unsigned n) {
  int i;
  for (i = 0; i < 4; i++) {
    putchar(n & 255);
    n >>= 8;
  }
}

int main(void) {
  int op;
  while ((op = getchar()) != EOF) {
    int mode = getchar();
    int q = getchar();
    int a = word(), b = word(), c = word(), d = word(), e = word();
    int value;
    fx_clear();
    fx_set_mode(mode);
    switch (op) {
    case 0: value = fx_add(a, b); break;
    case 1: value = fx_sub(a, b); break;
    case 2: value = fx_mul_q(a, b, q); break;
    case 3: value = fx_div_q(a, b, q); break;
    case 4: value = fx_mod(a, b); break;
    case 5: value = fx_rescale(a, q, c); break;
    case 6: value = fx_floor_q(a, q); break;
    case 7: value = fx_ceil_q(a, q); break;
    case 8: value = fx_round_q(a, q); break;
    case 9: value = fx_sqrt_q(a, q); break;
    case 10: value = fx_hypot(a, b); break;
    case 11: value = fx_lerp_q(a, b, c, q); break;
    case 12: value = fx_map(a, b, c, d, e); break;
    case 13: value = fx_sin_q(a, q); break;
    case 14: value = fx_cos_q(a, q); break;
    case 15: value = fx_tan_q(a, q); break;
    case 16: value = fx_atan_q(a, q); break;
    case 17: value = fx_atan2_q(a, b, q); break;
    case 18: value = fx_log_q(a, q); break;
    case 19: value = fx_log10_q(a, q); break;
    case 20: value = fx_exp_q(a, q); break;
    case 21: value = fx_pow_q(a, b, q); break;
    case 22: value = fx_min(a, b); break;
    case 23: value = fx_max(a, b); break;
    case 24: value = fx_clamp(a, b, c); break;
    default: return 1;
    }
    send(value);
    send(fx_status());
  }
  return 0;
}
