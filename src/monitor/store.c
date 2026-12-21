/** @file File-backed flash. Publish a complete snapshot by same-directory
 * rename. */
#include "store.h"
#include "checksum.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif
static const char *path;
static char temp[4096];
static unsigned char disk[9 + SLOTS * (NAME_BYTES + 4 + LIMIT)];
static Store next;

static Word read32(const unsigned char *p) {
  return (Word)p[0] | (Word)p[1] << 8 | (Word)p[2] << 16 | (Word)p[3] << 24;
}
static void write32(unsigned char *p, Word n) {
  int i;
  for (i = 0; i < 4; i++, n >>= 8)
    p[i] = (unsigned char)n;
}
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
/** A separate lock survives replacement of the data file. Held until process
 * exit. */
static int lock_store(const char *file) {
  if (!*file || strlen(file) > sizeof temp - 8)
    return 0;
  strcat(strcpy(temp, file), ".lock");
#ifdef _WIN32
  if (CreateFileA(temp, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
                  FILE_ATTRIBUTE_NORMAL, NULL) == INVALID_HANDLE_VALUE)
    return 0;
#else
  {
    int fd = open(temp, O_CREAT | O_RDWR, 0600);
    if (fd < 0 || flock(fd, LOCK_EX | LOCK_NB))
      return 0;
  }
#endif
  strcat(strcpy(temp, file), ".tmp");
  return 1;
}
int store_open(const char *file, Store *s) {
  FILE *f;
  int i, ok;
  unsigned char *p = disk + 5;
  memset(s, 0, sizeof *s);
  path = file;
  if (!path)
    return 1;
  if (!lock_store(path))
    return 0;
  f = fopen(path, "rb");
  if (!f)
    return errno == ENOENT;
  ok = fread(disk, 1, sizeof disk, f) == sizeof disk && getc(f) == EOF &&
       !ferror(f);
  fclose(f);
  if (!ok || memcmp(disk, "MON1", 4) || disk[4] > SLOTS ||
      read32(disk + sizeof disk - 4) != cvm_checksum(disk, sizeof disk - 4))
    return 0;
  s->boot = disk[4];
  for (i = 0; i < SLOTS; i++) {
    Slot *slot = &s->slots[i];
    memcpy(slot->name, p, NAME_BYTES);
    p += NAME_BYTES;
    slot->length = read32(p);
    p += 4;
    if (slot->name[NAME_BYTES - 1] || slot->length > LIMIT)
      return 0;
    if (slot->length) {
      if (!slot_valid(slot->name) || slot_number(s, slot->name) != i)
        return 0;
      memcpy(slot->image, p, slot->length);
    } else if (slot->name[0] || s->boot == (unsigned)i + 1)
      return 0;
    p += LIMIT;
  }
  return 1;
}
int store_save(const Store *s) {
  FILE *f;
  int i, ok;
  unsigned char *p = disk + 5;
  if (!path)
    return 1;
  memcpy(disk, "MON1", 4);
  disk[4] = (unsigned char)s->boot;
  for (i = 0; i < SLOTS; i++) {
    const Slot *slot = &s->slots[i];
    memcpy(p, slot->name, NAME_BYTES);
    p += NAME_BYTES;
    write32(p, slot->length);
    p += 4;
    memcpy(p, slot->image, LIMIT);
    p += LIMIT;
  }
  write32(p, cvm_checksum(disk, sizeof disk - 4));
  f = fopen(temp, "wb");
  if (!f)
    return 0;
  ok = fwrite(disk, 1, sizeof disk, f) == sizeof disk;
  if (fclose(f))
    ok = 0;
#ifdef _WIN32
  if (ok)
    ok = MoveFileExA(temp, path,
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  if (ok)
    ok = rename(temp, path) == 0;
#endif
  if (!ok)
    remove(temp);
  return ok;
}
static int publish(Store *s) {
  if (!store_save(&next))
    return 0;
  *s = next;
  return 1;
}
int slot_install(Store *s, const char *name, const unsigned char *image,
                 Word length) {
  int i = slot_number(s, name);
  Slot *slot;
  if (!slot_valid(name) || !length || length > LIMIT)
    return 0;
  if (i < 0)
    i = slot_number(s, "");
  if (i < 0)
    return 0;
  next = *s;
  slot = &next.slots[i];
  memset(slot, 0, sizeof *slot);
  strcpy(slot->name, name);
  slot->length = length;
  memcpy(slot->image, image, length);
  return publish(s);
}
int slot_change(Store *s, const char *name, int erase) {
  int i = slot_number(s, name);
  next = *s;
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
  return publish(s);
}
