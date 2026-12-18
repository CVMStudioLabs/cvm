/** @file
 * @brief Bind board services to the native call interface.
 */
#ifndef CVM_HAL_H
#define CVM_HAL_H
#include "../cvm.h"
#include "../cvm_devices.h"
#include "events.h"

/** SDK release of the linked library. */
const char *cvm_hal_version(void);

/** Console callbacks follow the existing Cvm convention. The device
   callbacks below return zero on success and nonzero on failure. */
typedef struct {
  void *context;
  int (*input)(void *);
  int (*output)(int, void *);
} CvmConsole;

typedef struct {
  void *context;
  int (*receive)(void *, unsigned char *);
  int (*transmit)(void *, unsigned char);
} CvmUart;

typedef struct {
  const unsigned char *input;
  size_t length, position;
  unsigned char *output;
  size_t capacity, used;
} CvmBufferConsole;

void cvm_console_attach(Cvm *vm, const CvmConsole *console);
void cvm_console_uart(Cvm *vm, CvmUart *uart);
void cvm_console_buffer(Cvm *vm, CvmBufferConsole *buffer);

typedef struct {
  void *context;
  int (*set)(void *, Word mask, Word *output);
  int (*clear)(void *, Word mask, Word *output);
  int (*read)(void *, Word *input);
} CvmGpio;

typedef struct {
  void *context;
  int (*millis)(void *, Word *now);
  int (*delay_ms)(void *, Word duration, Word *now);
} CvmTimer;

typedef struct {
  void *context;
  int (*transfer)(void *, unsigned char tx, unsigned char *rx);
} CvmSpi;

typedef struct {
  void *context;
  int (*write)(void *, Word address, Word reg, unsigned char byte);
  int (*read)(void *, Word address, Word reg, unsigned char *byte);
} CvmI2c;

/** Transfer at most count bytes. Return a CVM_I2C status and report
 * the completed prefix in done. Buffer storage expires on return. */
typedef unsigned (*CvmI2cTransfer)(void *context, int sending, Word address,
                                   Word reg, unsigned char *data, Word count,
                                   Word *done);

/** The board interprets line identifiers. Drivers return physical levels.
   The HAL converts these to logical 0 or 1 using the mapping polarity. */
typedef struct {
  Word device, service, line;
  int active_low;
} CvmPin;

typedef struct {
  void *context;
  const CvmPin *pins;
  Word count;
  int (*toggle)(void *, Word line, Word *level);
  int (*get)(void *, Word line, Word *level);
} CvmBoard;

/** Initialize in place. Keep the HAL and registered drivers alive and
   unchanged while running. Register only the services the guest may use. */
typedef struct {
  CvmHost host;
  CvmNative services[CVM_FIXED_MATH_OP + 1];
  const Cvm *fixed_vm;
  const Cvm *float_vm;
  const CvmBoard *board;
  CvmEventQueue *events;
  const Cvm *event_vm;
  const CvmGpio *gpio;
  const CvmUart *uart;
  const CvmTimer *timer;
  const CvmSpi *spi;
  const CvmI2c *i2c;
  const Cvm *transfer_vm;
  CvmI2cTransfer transfer;
} CvmHal;

/** Clear the bindings before registering any devices. */
void cvm_hal_init(CvmHal *hal);
/** Bind fixed arithmetic and math to one VM. NULL detaches both services. */
void cvm_hal_fixed(CvmHal *hal, const Cvm *vm);
/** Bind native floating-point arithmetic to this VM. NULL disables it. */
int cvm_hal_float(CvmHal *hal, const Cvm *vm);
/** Bind to this VM only. A NULL queue disables guest polling. */
int cvm_hal_events(CvmHal *hal, const Cvm *vm, CvmEventQueue *queue);
int cvm_hal_available(const CvmHal *hal, Word service, Word device);
/** NULL detaches the board. Invalid maps return -1 without changing bindings.
 */
int cvm_hal_board(CvmHal *hal, const CvmBoard *board);
void cvm_hal_gpio(CvmHal *hal, const CvmGpio *gpio);
void cvm_hal_uart(CvmHal *hal, const CvmUart *uart);
void cvm_hal_timer(CvmHal *hal, const CvmTimer *timer);
void cvm_hal_spi(CvmHal *hal, const CvmSpi *spi);
void cvm_hal_i2c(CvmHal *hal, const CvmI2c *i2c);
/** Opt in to recoverable transfers using the bound I2C context and VM.
 * Pass NULL for vm to unbind both services. */
void cvm_hal_transfers(CvmHal *hal, const Cvm *vm, CvmI2cTransfer transfer);
#endif
