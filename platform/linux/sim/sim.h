#ifndef CVM_SIM_H
#define CVM_SIM_H
#include "hal/hal.h"
#include <stdio.h>

typedef struct {
  int simulate, uart_console;
} HostOptions;

typedef struct {
  CvmHal hal;
  CvmGpio gpio;
  CvmUart uart;
  CvmTimer timer;
  CvmSpi spi;
  CvmI2c bus;
  Word input, output, writes, millis;
  unsigned char i2c[256];
} Sim;

/* NULL input reserves stdin for debugger commands. */
const CvmHost *hosted_init(Sim *sim, Cvm *vm, const HostOptions *options,
                           FILE *input);
void sim_reset(Sim *sim);
int host_option(char **argv, int *index, HostOptions *options);
#endif
