/** @file Fault-inject each sector erase and page write of a replacement. */
#include "flash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "failed line %d\n", __LINE__);                           \
      exit(1);                                                                 \
    }                                                                          \
  } while (0)
static unsigned char bytes[STORAGE], backup[STORAGE], data[LIMIT];
static int remaining = -1, operations, overlap;
const unsigned char *flash_base(void) { return overlap ? NULL : bytes; }

/** Simulate power loss partway through a write, then ignore further writes. */
static Word extent(Word length) {
  ++operations;
  if (remaining < 0)
    return length;
  if (!remaining)
    return 0;
  return --remaining ? length : 13;
}
void flash_erase(Word pos) {
  CHECK(pos <= STORAGE - SECTOR && !(pos % SECTOR));
  memset(bytes + pos, 255, extent(SECTOR));
}
void flash_write(Word pos, const unsigned char *src) {
  Word n = extent(PAGE), i;
  CHECK(pos <= STORAGE - PAGE && !(pos % PAGE));
  for (i = 0; i < n; ++i)
    bytes[pos + i] &= src[i];
}

int main(int argc, char **argv) {
  Store s;
  int i, count;
  CHECK(argc == 2);
  memset(bytes, 255, sizeof bytes);
  memset(data, 37, sizeof data);
  CHECK(store_open(NULL, &s) && !s.boot);
  CHECK(slot_install(&s, "a", data, 350));
  CHECK(slot_install(&s, "b", data, 128));
  CHECK(slot_change(&s, "a", 0));
  CHECK(!slot_install(&s, "c", data, 1));
  memcpy(backup, bytes, STORAGE);
  memset(data, 96, sizeof data);
  operations = 0;
  CHECK(slot_install(&s, "a", data, 4123));
  count = operations;
  CHECK(store_open(NULL, &s) && s.boot == 1 && s.slots[0].length == 4123);
  if (!strcmp(argv[1], "interrupt")) {
    for (i = 1; i <= count; ++i) {
      memcpy(bytes, backup, STORAGE);
      CHECK(store_open(NULL, &s));
      remaining = i;
      CHECK(!slot_install(&s, "a", data, 4123));
      CHECK(store_open(NULL, &s) && s.boot == 1);
      CHECK(s.slots[0].length == 350 && s.slots[0].image[0] == 37);
      CHECK(s.slots[1].length == 128 && s.slots[1].image[0] == 37);
    }
  } else if (!strcmp(argv[1], "corruption")) {
    bytes[s.slots[0].image - bytes] ^= 1;
    CHECK(store_open(NULL, &s) && s.slots[0].length == 350);
    bytes[s.slots[1].image - bytes] ^= 1;
    CHECK(store_open(NULL, &s) && !s.boot && !s.slots[0].length);
  } else if (!strcmp(argv[1], "capacity")) {
    CHECK(slot_install(&s, "b", data, LIMIT));
    CHECK(store_open(NULL, &s) && !memcmp(s.slots[1].image, data, LIMIT));
    CHECK(slot_change(&s, "a", 1));
    CHECK(store_open(NULL, &s) && !s.boot && !s.slots[0].length);
    overlap = 1;
    CHECK(!store_open(NULL, &s) && !slot_install(&s, "a", data, 1));
  } else
    return 2;
  return 0;
}
