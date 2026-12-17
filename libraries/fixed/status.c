#include "internal.h"

static int policy;
static int errors;

int fx_mode(void) { return policy; }
int fx_status(void) { return errors; }
void fx_clear(void) { errors = 0; }
void fx_fault(int flags) { errors |= flags; }
int fx_valid_q(int bits) { return bits >= 0 && bits <= 31; }

int fx_set_mode(int mode) {
  if (mode < FX_SATURATE || mode > FX_WRAP) {
    fx_fault(FX_INVALID);
    return -1;
  }
  policy = mode;
  return 0;
}
