/** @file order.c
 *  @brief Compute shortages and arrange the bill of materials by name.
 */
#include <stdlib.h>
#include <string.h>
#include "order.h"

/**
 * @brief Deduct existing stock from the quantity needed for a batch.
 * @param part Component with nonnegative quantities.
 * @param kits Number of kits to assemble.
 * @return Units to buy, or zero when there is enough stock.
 */
int shortage(const Part *part, int kits) {
  int needed = kits * part->per_kit;

  if (needed <= part->on_hand)
    return 0;
  return needed - part->on_hand;
}

/**
 * @brief Compare two records for the standard library sort callback.
 * @param left First Part record.
 * @param right Second Part record.
 * @return Negative, zero or positive according to component name order.
 */
static int compare_names(const void *left, const void *right) {
  const Part *a = left;
  const Part *b = right;

  return strcmp(a->name, b->name);
}

/**
 * @brief Alphabetize components in place.
 * @param[in,out] parts Working inventory.
 * @param count Number of records.
 */
void sort_parts(Part *parts, int count) {
  qsort(parts, count, sizeof(Part), compare_names);
}
