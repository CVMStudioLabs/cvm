#ifndef CVM_SIM_H
#define CVM_SIM_H
#include "sim/emc2101.h"
#include <stdio.h>
#define SIM_EVENT_CAPACITY 16

typedef struct {
  const char *name, *led, *button, *color;
  const CvmPin *pins;
  Word count;
} SimProfile;

typedef struct {
  const SimProfile *profile;
  int uart_console, with_sensor, celsius;
} HostOptions;

typedef struct {
  CvmHal hal;
  CvmEventQueue events;
  CvmEvent records[SIM_EVENT_CAPACITY];
  const SimProfile *profile;
  CvmBoard board;
  CvmGpio gpio;
  CvmUart uart;
  CvmTimer timer;
  CvmSpi spi;
  CvmSimBus bus;
  CvmSimDevice bank;
  CvmSimEmc2101 sensor;
  Word input, output, writes, millis;
  unsigned char i2c[256];
} Sim;

/* NULL input reserves stdin for debugger commands. */
const CvmHost *hosted_init(Sim *sim, Cvm *vm, const HostOptions *options,
                           FILE *input);
int sim_parse_temperature(const char *text, int *out);
void sim_reset(Sim *sim);
int host_option(char **argv, int *index, HostOptions *options);
#endif
