#include "sim/i2c.h"
#include <string.h>

int main(void) {
  return strcmp(cvm_version(), CVM_VERSION) ||
         strcmp(cvm_hal_version(), CVM_VERSION) ||
         strcmp(cvm_sim_version(), CVM_VERSION);
}
