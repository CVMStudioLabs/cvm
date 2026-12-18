/** @file report.c
 *  @brief Format a shopping list in dollars and cents.
 */
#include <stdio.h>
#include "order.h"

/**
 * @brief Print a nonnegative amount with two decimal places.
 * @param cents Price in cents.
 */
static void print_price(long cents) {
  printf("$%ld.%02ld\n", cents / 100, cents % 100);
}

/**
 * @brief Print only parts that must be purchased and total the batch cost.
 * @param parts Inventory in display order.
 * @param count Number of components.
 * @param kits Number of kits to assemble.
 */
void print_order(const Part *parts, int count, int kits) {
  int i;
  int buy;
  long cost;
  long total = 0;

  printf("Shopping list for %d kits\n", kits);
  puts("Component      Buy   Cost");
  for (i = 0; i < count; ++i) {
    buy = shortage(&parts[i], kits);
    if (buy > 0) {
      cost = (long)buy * parts[i].cents;
      total += cost;
      printf("%-14s %3d   ", parts[i].name, buy);
      print_price(cost);
    }
  }
  printf("Total: ");
  print_price(total);
}
