/** @file convert.c
 *  @brief Convert whole minutes to seconds.
 */
#include "convert.h"

/** Return the number of seconds in a short duration. */
int seconds(int minutes)
{
  int result = minutes * 60;
  return result;
}
