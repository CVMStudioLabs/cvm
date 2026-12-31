/** @file Hardware boundary shared with the host test fixture. */
#ifndef CVM_PICO_IO_H
#define CVM_PICO_IO_H
#include "cvm.h"
void board_init(void);
void io_init(void);
void io_clear(void);
Word io_level(void);
Word io_toggle(void);
Word io_millis(void);
void io_sleep(Word duration);
void io_bus_reset(void);
#define IO_TIMEOUT (-2)
int io_write(Word addr, const unsigned char *data, Word count, int more);
int io_read(Word addr, unsigned char *data, Word count);
void scan_begin(void);
int scan_data(int release);
int scan_clock(int release);
void scan_end(void);
int scan_bus(unsigned char found[128]);
#endif
