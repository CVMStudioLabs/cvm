/** @file main.c
 *  @brief Plan a small batch of thermometer kits using sample prices.
 */
#include "order.h"

/** Batch size for this shopping list. */
#define KITS 4

/** A working copy of the stock list, deliberately in shelf order. */
static Part stock[] = {
  {"TMP102", 1, 1, 495},
  {"Pico 2", 1, 2, 500},
  {"Jumper", 4, 20, 12},
  {"SSD1306", 1, 3, 1995},
  {"Cable", 2, 5, 150}
};

/**
 * @brief Sort the records in place and print the shopping list.
 * @return Zero after displaying the report.
 */
int main(void) {
  int count = sizeof stock / sizeof stock[0];

  sort_parts(stock, count);
  print_order(stock, count, KITS);
  return 0;
}
