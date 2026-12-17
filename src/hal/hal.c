#include "hal.h"

const char *cvm_hal_version(void) { return CVM_VERSION; }

static const CvmPin *find_pin(const CvmBoard *board, Word service,
                              Word device) {
  Word i;
  if (!board)
    return NULL;
  for (i = 0; i < board->count; i++) {
    const CvmPin *pin = &board->pins[i];
    if (pin->device == device && pin->service == service)
      return pin;
  }
  return NULL;
}

int cvm_hal_available(const CvmHal *hal, Word service, Word device) {
  if (service >= hal->host.native_count || !hal->services[service].call)
    return 0;
  if (service == CVM_GPIO_TOGGLE || service == CVM_GPIO_GET)
    return find_pin(hal->board, service, device) != NULL;
  return device == CVM_DEFAULT_DEVICE;
}

static int version(void *ctx, const Word *args, Word *result) {
  (void)ctx;
  (void)args;
  *result = 0x00010000u;
  return 0;
}

static int available(void *ctx, const Word *args, Word *result) {
  *result = cvm_hal_available(ctx, args[0], args[1]);
  return 0;
}

void cvm_hal_init(CvmHal *hal) {
  static const CvmHal empty = {0};
  *hal = empty;
  hal->host.context = hal;
  hal->host.natives = hal->services;
  hal->host.native_count = sizeof hal->services / sizeof hal->services[0];
  hal->services[CVM_HAL_VERSION].call = version;
  hal->services[CVM_HAL_AVAILABLE].arity = 2;
  hal->services[CVM_HAL_AVAILABLE].call = available;
}

static int access_pin(CvmHal *hal, Word service, Word device, Word *result) {
  const CvmBoard *board = hal->board;
  const CvmPin *pin = find_pin(board, service, device);
  Word level;
  int rc;
  if (!pin)
    return -1;
  if (service == CVM_GPIO_TOGGLE)
    rc = board->toggle(board->context, pin->line, &level);
  else
    rc = board->get(board->context, pin->line, &level);
  if (rc)
    return rc;
  *result = (level != 0) != (pin->active_low != 0);
  return 0;
}

static int toggle(void *ctx, const Word *args, Word *result) {
  return access_pin(ctx, CVM_GPIO_TOGGLE, args[0], result);
}

static int get(void *ctx, const Word *args, Word *result) {
  return access_pin(ctx, CVM_GPIO_GET, args[0], result);
}

int cvm_hal_board(CvmHal *hal, const CvmBoard *board) {
  Word i, j;
  int output = 0, input = 0;
  if (board && board->count && !board->pins)
    return -1;
  for (i = 0; board && i < board->count; i++) {
    const CvmPin *pin = &board->pins[i];
    if (pin->device == CVM_DEFAULT_DEVICE)
      return -1;
    if (pin->service == CVM_GPIO_TOGGLE && board->toggle)
      output = 1;
    else if (pin->service == CVM_GPIO_GET && board->get)
      input = 1;
    else
      return -1;
    for (j = 0; j < i; j++)
      if (pin->device == board->pins[j].device &&
          pin->service == board->pins[j].service)
        return -1;
  }
  hal->board = board;
  hal->services[CVM_GPIO_TOGGLE].arity = 1;
  hal->services[CVM_GPIO_TOGGLE].call = output ? toggle : NULL;
  hal->services[CVM_GPIO_GET].arity = 1;
  hal->services[CVM_GPIO_GET].call = input ? get : NULL;
  return 0;
}
