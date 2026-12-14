#include <cvm_io.h>

int main(void) {
  i2c_write(0x50, 7, 42);
  return i2c_read(0x50, 7) != 42;
}
