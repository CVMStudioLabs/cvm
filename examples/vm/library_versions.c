#include <cvm_libraries.h>
#include <string.h>

int main(void) {
  return strcmp(cvm_guest_version(), CVM_VERSION) ||
         strcmp(cvm_peripherals_version(), CVM_VERSION);
}
