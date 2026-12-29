/** @file Independent staging and verification before publication. */
#ifndef MON_LOADER_H
#define MON_LOADER_H
#include "debug.h"
#include <stdio.h>
#include <string.h>
#ifndef CVM_PICO2
#include "sim.h"
#endif
#include "store.h"
#define RAM 131072u
#define REGISTERS 2048u
#define FRAMES 256u
extern Store store;
#ifndef CVM_PICO2
extern Sim sim;
#endif
void reset_devices(void);
int delay_pending(void);
void cancel_upload(void);
const char *load_cell(CvmState *state, Word prefix);
const Slot *lookup_image(const char *name);
extern Cvm vm;
extern const CvmHost *host;
const char *prepare(CvmState *state, const Slot *slot);
const char *transfer(int n, char **v);
int number(const char *s, Word *value);
int unhex(const char *s, unsigned char *out, Word capacity);
Word fingerprint(const Slot *slot);
#endif
