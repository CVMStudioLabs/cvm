/** @file Verify capacity, selection and replacement on the host store. */
#include "monitor/store.h"
#include <string.h>
static Store s;
int main(void) {
  const unsigned char data[] = {0, 1, 2};
  if (!store_open(NULL, &s) || slot_valid("../bad") || slot_valid("-"))
    return 1;
  if (!slot_install(&s, "one", data, 2) || !slot_install(&s, "two", data, 2))
    return 2;
  if (slot_install(&s, "three", data, 1) ||
      slot_install(&s, "one", data, LIMIT + 1))
    return 3;
  if (!slot_change(&s, "one", 0) || !slot_install(&s, "one", data, 3) ||
      s.boot != 1 || s.slots[0].length != 3)
    return 4;
  return !slot_change(&s, "one", 1) || s.boot || slot_number(&s, "one") != -1;
}
