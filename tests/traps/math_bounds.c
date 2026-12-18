#include <cvm_devices.h>
#include <cvm_math_ops.h>
int main(void) {
  double x = 1.25, result;
  return __cvm_native(CVM_MATH_OP, CVM_M_MODF, &x, 0, &result, 0xfffffffcU);
}
