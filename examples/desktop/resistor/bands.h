/** @file bands.h
 *  @brief Public interface for four-band resistor labels.
 */
#ifndef BANDS_H
#define BANDS_H

/** Three resistance bands. The tolerance band is always gold. */
typedef struct {
  const char *first;      /**< Tens digit. */
  const char *second;     /**< Ones digit. */
  const char *multiplier; /**< Power of ten. */
} Bands;

int encode_bands(long ohms, Bands *bands);

#endif
