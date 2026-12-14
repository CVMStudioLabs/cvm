#ifndef CVM_SIM_H
#define CVM_SIM_H
#include "../include/cvm_devices.h"
#include "cvm.h"

/* Hosted simulation only. The portable VM does not link this module. */
typedef struct {
  CvmHost host;
  Cvm *vm;
  Word input, output, writes, millis;
  unsigned char i2c[256];
} Sim;

void sim_init(Sim *sim, Cvm *vm);
/* Parse a target option at argv[*index], consuming its optional second word.
   Return 1 for a match, 0 for another option or -1 for an invalid target. */
int target_option(char **argv, int *index, int *simulate);
#endif
