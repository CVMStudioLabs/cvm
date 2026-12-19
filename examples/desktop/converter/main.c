/** @file main.c
 *  @brief Demonstrate a call into another source file.
 */
#include <stdio.h>
#include "convert.h"

/** Print the duration in seconds and report success. */
int main(void)
{
  int duration = 7;
  int total = seconds(duration);
  printf("%d minutes = %d seconds\n", duration, total);
  return 0;
}
