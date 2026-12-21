/** @file Copy-on-write XIP slots with two alternating directory sectors. */
#include "flash.h"
#include "checksum.h"
#include <string.h>

#define ENTRY (NAME_BYTES + 9)
#define BANK_OFFSET(i) (2 * SECTOR + (i) * LIMIT)
static const unsigned char *base;
static Word generation;
static int current;

static Word get32(const unsigned char *p) {
  return (Word)p[0] | (Word)p[1] << 8 | (Word)p[2] << 16 | (Word)p[3] << 24;
}
static void put32(unsigned char *p, Word n) {
  int i;
  for (i = 0; i < 4; ++i, n >>= 8)
    p[i] = (unsigned char)n;
}

/** Reject malformed metadata before dereferencing any image offset. */
static int recover(Store *s, const unsigned char *page) {
  int i;
  const unsigned char *p = page + 9;
  memset(s, 0, sizeof *s);
  if (memcmp(page, "CVP1", 4) || page[8] > SLOTS ||
      cvm_checksum(page, PAGE - 4) != get32(page + PAGE - 4))
    return 0;
  s->boot = page[8];
  for (i = 0; i < SLOTS; ++i, p += ENTRY) {
    Slot *slot = &s->slots[i];
    slot->length = get32(p + 1);
    if (!slot->length) {
      if (s->boot == (unsigned)i + 1)
        return 0;
      continue;
    }
    memcpy(slot->name, p + 9, NAME_BYTES);
    if (p[0] >= BANKS || slot->length > LIMIT || slot->name[NAME_BYTES - 1] ||
        !slot_valid(slot->name) || slot_number(s, slot->name) != i)
      return 0;
    slot->image = base + BANK_OFFSET(p[0]);
    if ((i && slot->image == s->slots[0].image) ||
        cvm_checksum(slot->image, slot->length) != get32(p + 5))
      return 0;
  }
  return 1;
}

/** Select the newest intact snapshot, including across counter wrap. */
int store_open(const char *unused, Store *s) {
  int i;
  Store candidate;
  (void)unused;
  current = -1;
  generation = 0;
  memset(s, 0, sizeof *s);
  base = flash_base();
  if (!base)
    return 0;
  for (i = 0; i < 2; ++i) {
    const unsigned char *page = base + i * SECTOR;
    Word seq = get32(page + 4);
    if (recover(&candidate, page) &&
        (current < 0 ||
         (seq - generation < 0x80000000u && seq != generation))) {
      *s = candidate;
      generation = seq;
      current = i;
    }
  }
  return 1;
}

/** Publish only after the spare bank has been compared with the upload. */
int store_save(const Store *s) {
  unsigned char page[PAGE] = {0};
  int i, target = current == 0 ? 1 : 0;
  Word offset = target * SECTOR;
  unsigned char *p = page + 9;
  if (!base)
    return 0;
  memcpy(page, "CVP1", 4);
  put32(page + 4, generation + 1);
  page[8] = (unsigned char)s->boot;
  for (i = 0; i < SLOTS; ++i, p += ENTRY) {
    const Slot *slot = &s->slots[i];
    if (!slot->length)
      continue;
    p[0] = (unsigned char)((slot->image - base - 2 * SECTOR) / LIMIT);
    put32(p + 1, slot->length);
    put32(p + 5, cvm_checksum(slot->image, slot->length));
    memcpy(p + 9, slot->name, NAME_BYTES);
  }
  put32(page + PAGE - 4, cvm_checksum(page, PAGE - 4));
  flash_erase(offset);
  flash_write(offset, page);
  if (memcmp(base + offset, page, PAGE))
    return 0;
  current = target;
  generation++;
  return 1;
}

int slot_install(Store *s, const char *name, const unsigned char *image,
                 Word length) {
  Store next = *s;
  int index = slot_number(s, name);
  unsigned bank;
  Word offset, pos;
  unsigned char page[PAGE];
  Slot *slot;
  if (!base || !slot_valid(name) || !length || length > LIMIT)
    return 0;
  if (index < 0)
    index = slot_number(s, "");
  if (index < 0)
    return 0;
  for (bank = 0; bank < BANKS; ++bank) {
    offset = BANK_OFFSET(bank);
    if (base + offset != s->slots[0].image &&
        base + offset != s->slots[1].image)
      break;
  }
  if (bank == BANKS)
    return 0;
  for (pos = 0; pos < length; pos += PAGE) {
    Word count = length - pos < PAGE ? length - pos : PAGE;
    if (!(pos % SECTOR))
      flash_erase(offset + pos);
    memset(page, 255, PAGE);
    memcpy(page, image + pos, count);
    flash_write(offset + pos, page);
    if (memcmp(base + offset + pos, page, PAGE))
      return 0;
  }
  slot = &next.slots[index];
  memset(slot, 0, sizeof *slot);
  strcpy(slot->name, name);
  slot->length = length;
  slot->image = base + offset;
  if (!store_save(&next))
    return 0;
  *s = next;
  return 1;
}

int slot_change(Store *s, const char *name, int erase) {
  Store next = *s;
  int i = slot_number(s, name);
  if (!erase && !strcmp(name, "-"))
    next.boot = 0;
  else if (i < 0 || !*name)
    return 0;
  else if (!erase)
    next.boot = (unsigned)i + 1;
  else {
    memset(&next.slots[i], 0, sizeof(Slot));
    if (next.boot == (unsigned)i + 1)
      next.boot = 0;
  }
  if (!store_save(&next))
    return 0;
  *s = next;
  return 1;
}
