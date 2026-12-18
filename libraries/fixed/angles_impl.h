/** @file
 * @brief Circular CORDIC rotation and vectoring in Q2.30 radians.
 */

#define QUARTER 1686629713u
#define UNIT 1073741824

/* atan(2^-i) times 2^30, rounded to nearest. */
static const FxInt angles[31] = {
    843314857, 497837829, 263043837, 133525159, 67021687, 33543516, 16775851,
    8388437,   4194283,   2097149,   1048576,   524288,   262144,   131072,
    65536,     32768,     16384,     8192,      4096,     2048,     1024,
    512,       256,       128,       64,        32,       16,       8,
    4,         2,         1};

static FxInt down(FxInt x, FxInt bits) {
  if (x >= 0)
    return (FxWord)x >> bits;
  return -1 - (FxInt)((FxWord)(-1 - x) >> bits);
}

static FxInt bounded(FxInt x) {
  if (x > UNIT)
    return UNIT;
  if (x < -UNIT)
    return -UNIT;
  return x;
}

static void rotate(FxInt angle, FxInt bits, FxInt *sine, FxInt *cosine) {
  FxWide turns;
  FxInt i, quadrant, z, x = UNIT, y = 0;
  fx_shift(&turns, fx_magnitude(angle), bits < 30 ? 30 - bits : 0);
  if (bits == 31)
    fx_reduce(&turns, 1);
  z = fx_quotient(&turns, QUARTER);
  quadrant = turns.lo & 3;
  if (z) {
    x = 652032874; /* reciprocal CORDIC gain times 2^30 */
    for (i = 0; i < 31; i++) {
      FxInt dx = down(x, i), dy = down(y, i);
      if (z >= 0) {
        x -= dy;
        y += dx;
        z -= angles[i];
      } else {
        x += dy;
        y -= dx;
        z += angles[i];
      }
    }
    x = bounded(x);
    y = bounded(y);
  }
  *sine = (quadrant & 1) ? x : y;
  *cosine = (quadrant & 1) ? -y : x;
  if (quadrant >= 2) {
    *sine = -*sine;
    *cosine = -*cosine;
  }
  if (angle < 0)
    *sine = -*sine;
}

FX_SCOPE fixed_t fx_sin_q(FX_CONTEXT fixed_t angle, FxInt bits) {
  FxInt s, c;
  if (!fx_check(FX_PASS bits))
    return 0;
  rotate(angle, bits, &s, &c);
  return fx_rescale(FX_PASS s, 30, bits);
}

FX_SCOPE fixed_t fx_cos_q(FX_CONTEXT fixed_t angle, FxInt bits) {
  FxInt s, c;
  if (!fx_check(FX_PASS bits))
    return 0;
  rotate(angle, bits, &s, &c);
  return fx_rescale(FX_PASS c, 30, bits);
}

FX_SCOPE fixed_t fx_tan_q(FX_CONTEXT fixed_t angle, FxInt bits) {
  FxInt s, c;
  if (!fx_check(FX_PASS bits))
    return 0;
  rotate(angle, bits, &s, &c);
  return fx_div_q(FX_PASS s, c, bits);
}

/* Normalize both components together, leaving space for CORDIC gain. */
static FxWord direction(FxWord a, FxWord b) {
  FxInt x, y, i, z = 0;
  if (!a)
    return QUARTER;
  if (!b)
    return 0;
  while (a >= 0x20000000u || b >= 0x20000000u) {
    a >>= 1;
    b >>= 1;
  }
  while (a < 0x10000000u && b < 0x10000000u) {
    a <<= 1;
    b <<= 1;
  }
  x = a;
  y = b;
  for (i = 0; i < 31 && y; i++) {
    FxInt dx = down(x, i), dy = down(y, i);
    if (y > 0) {
      x += dy;
      y -= dx;
      z += angles[i];
    } else {
      x -= dy;
      y += dx;
      z -= angles[i];
    }
  }
  if (z < 0)
    return 0;
  return (FxWord)z > QUARTER ? QUARTER : (FxWord)z;
}

static FxInt radians(FX_CONTEXT FxWord z, FxInt negative, FxInt bits) {
  FxWide n;
  fx_shift(&n, z, bits == 31 ? 1 : 0);
  if (bits < 30)
    fx_reduce(&n, 30 - bits);
  return fx_finish(FX_PASS n.lo, n.hi, negative);
}

FX_SCOPE fixed_t fx_atan2_q(FX_CONTEXT fixed_t y, fixed_t x, FxInt bits) {
  FxWord z;
  if (!fx_check(FX_PASS bits))
    return 0;
  if (!x && !y) {
    fx_fault(FX_PASS FX_DOMAIN);
    return 0;
  }
  z = direction(fx_magnitude(x), fx_magnitude(y));
  if (x < 0)
    z = 2u * QUARTER - z;
  return radians(FX_PASS z, y < 0, bits);
}

FX_SCOPE fixed_t fx_atan_q(FX_CONTEXT fixed_t x, FxInt bits) {
  if (!fx_check(FX_PASS bits))
    return 0;
  return radians(FX_PASS direction((FxWord)1 << bits, fx_magnitude(x)), x < 0,
                 bits);
}
