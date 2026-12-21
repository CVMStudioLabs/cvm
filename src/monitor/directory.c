/** @file Shared application directory rules. */
#include "store.h"
#include <string.h>
int slot_valid(const char *name) {
  return *name && strlen(name) < NAME_BYTES && strcmp(name, "-") &&
         !name[strspn(name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwx"
                            "yz0123456789_-")];
}
int slot_number(const Store *s, const char *name) {
  int i;
  for (i = 0; i < SLOTS; i++)
    if (!strcmp(s->slots[i].name, name))
      return i;
  return -1;
}
