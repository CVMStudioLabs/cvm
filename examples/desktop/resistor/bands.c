/** @file bands.c
 *  @brief Convert an exact whole-ohm resistance to two digits and a multiplier.
 */
#include "bands.h"

/** Index each color by its digit or its power of ten. */
static const char *colors[] = {
  "black", "brown", "red", "orange", "yellow",
  "green", "blue", "violet", "grey", "white"
};

/**
 * @brief Remove trailing zeros until two significant digits remain.
 * @param ohms Resistance in ohms, from 10 through 99000000.
 * @param[out] bands Destination for color names with static lifetime.
 * @return One on success, zero if the value is out of range or requires rounding.
 */
int encode_bands(long ohms, Bands *bands) {
  int exponent = 0;

  if (ohms < 10 || ohms > 99000000)
    return 0;

  while (ohms >= 100) {
    if (ohms % 10 != 0)
      return 0;
    ohms /= 10;
    ++exponent;
  }

  bands->first = colors[ohms / 10];
  bands->second = colors[ohms % 10];
  bands->multiplier = colors[exponent];
  return 1;
}
