#include "hal.h"

static int millis(void *ctx, const Word *args, Word *result) {
  const CvmTimer *timer = ((CvmHal *)ctx)->timer;
  (void)args;
  return timer->millis(timer->context, result);
}

static int delay(void *ctx, const Word *args, Word *result) {
  const CvmTimer *timer = ((CvmHal *)ctx)->timer;
  return timer->delay_ms(timer->context, args[0], result);
}

void cvm_hal_timer(CvmHal *hal, const CvmTimer *timer) {
  hal->timer = timer;
  hal->services[CVM_MILLIS].call = timer && timer->millis ? millis : NULL;
  hal->services[CVM_DELAY_MS].arity = 1;
  hal->services[CVM_DELAY_MS].call = timer && timer->delay_ms ? delay : NULL;
}
