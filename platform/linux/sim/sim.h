#ifndef CVM_SIM_H
#define CVM_SIM_H
#include "sim/emc2101.h"
#include "sim/tmp102.h"
#include "sim/ssd1306.h"
#include <stdio.h>
#define SIM_CHANGES 256
typedef struct {
  enum { INPUT_CONTROL, INPUT_GPIO, INPUT_EVENT } kind;
  CvmEvent event;
  Word time, address;
  const char *name;
  int value;
} SimChange;

#define SIM_EVENT_CAPACITY 16

typedef struct {
  const char *name, *led, *button, *color;
  const CvmPin *pins;
  Word count;
} SimProfile;

typedef struct {
  const SimProfile *profile;
  int uart_console, with_sensor, celsius, with_oled;
  int files;
  const char *trace;
  int with_tmp102, tmp_celsius;
  Word oled_address;
} HostOptions;

typedef struct {
  CvmHal hal;
  const Cvm *vm;
  int allow_files;
  FILE *files[CVM_STREAM_COUNT];
  unsigned char busy[CVM_STREAM_COUNT];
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
  CvmSimTmp102 tmp102;
  CvmSimOled display;
  Word oled_address;
  SimChange trace[SIM_CHANGES];
  unsigned changes, next_change;
  FILE *capture;
  /* Optional host pacing, never part of the guest clock. */
  int (*before_delay)(void *, Word);
  const char *live_snapshot;
  Word input, output, writes, millis;
  unsigned char i2c[256];
} Sim;

/* NULL input reserves stdin for debugger commands. */
const CvmHost *hosted_init(Sim *sim, Cvm *vm, const HostOptions *options,
                           FILE *input);
int sim_parse_temperature(const char *text, int *out);
void hosted_close(Sim *sim);
void sim_reset(Sim *sim);
int host_option(char **argv, int *index, HostOptions *options);
int sim_load_trace(Sim *s, const char *path);
void sim_advance(Sim *s, Word delta);
int sim_frame(const Sim *s, FILE *file);
void sim_snapshot(Sim *s, FILE *out);
void sim_preview(const Sim *s, FILE *file);
#endif
