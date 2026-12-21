/** @file Two application slots. Zero means no automatic startup. */
#ifndef MON_STORE_H
#define MON_STORE_H
#include "cvm.h"
#define LIMIT 131072u
#define SLOTS 2
#define NAME_BYTES 32
typedef struct {
  char name[NAME_BYTES];
  Word length;
#ifdef CVM_PICO2
  const unsigned char *image; /* Direct flash view. */
#else
  unsigned char image[LIMIT];
#endif
} Slot;
typedef struct {
  Slot slots[SLOTS];
  unsigned boot;
} Store;

int store_open(const char *file, Store *s);
int store_save(const Store *s);
int slot_number(const Store *s, const char *name);
int slot_valid(const char *name);
int slot_install(Store *s, const char *name, const unsigned char *image,
                 Word length);
int slot_change(Store *s, const char *name, int erase);
#endif
