/** @file
 * @brief Optional native arithmetic for IEEE binary32 and binary64 targets.
 */
#include "hal.h"
#ifndef CVM_NO_FLOAT
#include "../fp_bits.h"
#include "../fp_ops.h"
#include <string.h>

static int valid(const Cvm *vm, Word address, Word size) {
  return address && address < vm->memory_size &&
         size <= vm->memory_size - address;
}

static int read_number(const Cvm *vm, Word arg, int wide, double *out) {
  if (wide) {
    if (!valid(vm, arg, 8))
      return -1;
    fp_bytes(out, vm->memory + arg, 8);
  } else {
    float value;
    memcpy(&value, &arg, 4);
    *out = value;
  }
  return 0;
}

static int write_number(const Cvm *vm, Word dest, int wide, double x,
                        Word *out) {
  if (wide) {
    if (!valid(vm, dest, 8))
      return -1;
    fp_bytes(vm->memory + dest, &x, 8);
    *out = dest;
  } else {
    float value = (float)x;
    memcpy(out, &value, 4);
  }
  return 0;
}

#include "math_ops.h"
#include "decimal.h"

static int arithmetic(void *ctx, const Word *args, Word *result) {
  const Cvm *vm = ((CvmHal *)ctx)->float_vm;
  int wide = (args[0] & FP_DOUBLE) != 0;
  Word op = args[0] & ~((Word)FP_DOUBLE);
  double x, y = 0, z;
  if (op == FP_SIGNED || op == FP_UNSIGNED) {
    z = (op == FP_SIGNED && (args[1] >> 31)) ? -(double)(0u - args[1])
                                             : (double)args[1];
    return write_number(vm, args[3], wide, z, result);
  }
  if (read_number(vm, args[1], wide, &x))
    return -1;
  if ((op <= FP_DIV || (op >= FP_EQ && op <= FP_GE)) &&
      read_number(vm, args[2], wide, &y))
    return -1;
  switch (op) {
  case FP_ADD:
    z = wide ? x + y : (float)x + (float)y;
    break;
  case FP_SUB:
    z = wide ? x - y : (float)x - (float)y;
    break;
  case FP_MUL:
    z = wide ? x * y : (float)x * (float)y;
    break;
  case FP_DIV:
    z = wide ? x / y : (float)x / (float)y;
    break;
  case FP_NEG:
    z = -x;
    break;
  case FP_EQ:
    *result = x == y;
    return 0;
  case FP_NE:
    *result = x != y;
    return 0;
  case FP_LT:
    *result = x < y;
    return 0;
  case FP_LE:
    *result = x <= y;
    return 0;
  case FP_GT:
    *result = x > y;
    return 0;
  case FP_GE:
    *result = x >= y;
    return 0;
  case FP_TO_INT:
    if (!(x > -2147483649.0 && x < 2147483648.0))
      return -1;
    *result = x < 0 ? 0u - (Word)-x : (Word)x;
    return 0;
  case FP_TO_UINT:
    if (!(x > -1.0 && x < 4294967296.0))
      return -1;
    *result = (Word)x;
    return 0;
  case FP_CHANGE:
    z = x;
    wide = !wide;
    break;
  default:
    return -1;
  }
  return write_number(vm, args[3], wide, z, result);
}
#endif

int cvm_hal_float(CvmHal *hal, const Cvm *vm) {
  hal->float_vm = NULL;
  hal->services[CVM_FLOAT_OP].call = NULL;
  hal->services[CVM_MATH_OP].call = NULL;
  hal->services[CVM_DECIMAL_OP].call = NULL;
  if (!vm)
    return 0;
#ifndef CVM_NO_FLOAT
  if (fp_supported()) {
    hal->float_vm = vm;
    hal->services[CVM_FLOAT_OP].arity = 4;
    hal->services[CVM_FLOAT_OP].call = arithmetic;
    hal->services[CVM_MATH_OP].arity = 5;
    hal->services[CVM_MATH_OP].call = math_call;
    hal->services[CVM_DECIMAL_OP].arity = 5;
    hal->services[CVM_DECIMAL_OP].call = decimal_call;
    return 0;
  }
#endif
  return -1;
}
