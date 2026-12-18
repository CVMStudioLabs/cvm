/** @file order.h
 *  @brief Shared bill-of-materials records and purchasing operations.
 */
#ifndef ORDER_H
#define ORDER_H

/** Quantities count individual components. Prices are integer cents. */
typedef struct {
  const char *name;       /**< Display name and sort key. */
  int per_kit;            /**< Units required by one kit. */
  int on_hand;            /**< Units already in stock. */
  int cents;              /**< Price of one unit in cents. */
} Part;

int shortage(const Part *part, int kits);
void sort_parts(Part *parts, int count);
void print_order(const Part *parts, int count, int kits);

#endif
