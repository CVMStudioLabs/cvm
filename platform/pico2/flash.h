/** @file Offsets relative to the reserved end of flash. */
#ifndef MON_FLASH_H
#define MON_FLASH_H
#include "store.h"
#define SECTOR 4096u
#define PAGE 256u
#define BANKS (SLOTS + 1)
#define STORAGE (2 * SECTOR + BANKS * LIMIT)

/** Return NULL when the firmware would overlap the storage area. */
const unsigned char *flash_base(void);
/** Erase a sector or program a page from SRAM. */
void flash_erase(Word offset);
void flash_write(Word offset, const unsigned char *page);
#endif
