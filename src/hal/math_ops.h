/** @file
 * @brief Native implementation of the CVM2 guest math archive.
 */
#include "../../include/cvm_math_ops.h"
#include <errno.h>
#include <math.h>

static void put_word(const Cvm *vm, Word address, Word value) {
  int i;
  for (i = 0; i < 4; ++i)
    vm->memory[address + i] = (unsigned char)(value >> (8 * i));
}

/* Validate all guest ranges before publishing either result. Guest errno
   numbers are independent of the native C library's representation. */
static int math_call(void *ctx, const Word *args, Word *result) {
  const Cvm *vm = ((CvmHal *)ctx)->float_vm;
  Word op = args[0], aux = args[4], unused;
  double x, y = 0, z, whole = 0;
  int exponent = 0, saved = errno, status;
  if (read_number(vm, args[1], 1, &x) || !valid(vm, args[3], 8))
    return -1;
  if ((op == CVM_M_ATAN2 || op == CVM_M_POW || op == CVM_M_FMOD) &&
      read_number(vm, args[2], 1, &y))
    return -1;
  if ((op == CVM_M_FREXP && !valid(vm, aux, 4)) ||
      (op == CVM_M_MODF && !valid(vm, aux, 8)))
    return -1;
  if (op == CVM_M_LDEXP)
    exponent = (aux >> 31) ? -1 - (int)~aux : (int)aux;
  errno = 0;
  switch (op) {
  case CVM_M_ACOS:
    z = acos(x);
    break;
  case CVM_M_ASIN:
    z = asin(x);
    break;
  case CVM_M_ATAN:
    z = atan(x);
    break;
  case CVM_M_ATAN2:
    z = atan2(x, y);
    break;
  case CVM_M_COS:
    z = cos(x);
    break;
  case CVM_M_SIN:
    z = sin(x);
    break;
  case CVM_M_TAN:
    z = tan(x);
    break;
  case CVM_M_COSH:
    z = cosh(x);
    break;
  case CVM_M_SINH:
    z = sinh(x);
    break;
  case CVM_M_TANH:
    z = tanh(x);
    break;
  case CVM_M_EXP:
    z = exp(x);
    break;
  case CVM_M_FREXP:
    z = frexp(x, &exponent);
    break;
  case CVM_M_LDEXP:
    z = ldexp(x, exponent);
    break;
  case CVM_M_LOG:
    z = log(x);
    break;
  case CVM_M_LOG10:
    z = log10(x);
    break;
  case CVM_M_MODF:
    z = modf(x, &whole);
    break;
  case CVM_M_POW:
    z = pow(x, y);
    break;
  case CVM_M_SQRT:
    z = sqrt(x);
    break;
  case CVM_M_CEIL:
    z = ceil(x);
    break;
  case CVM_M_FABS:
    z = fabs(x);
    break;
  case CVM_M_FLOOR:
    z = floor(x);
    break;
  case CVM_M_FMOD:
    z = fmod(x, y);
    break;
  default:
    errno = saved;
    return -1;
  }
  status = errno;
  errno = saved;
  if (op == CVM_M_FREXP)
    put_word(vm, aux, (Word)exponent);
  if (op == CVM_M_MODF)
    write_number(vm, aux, 1, whole, &unused);
  write_number(vm, args[3], 1, z, &unused);
  /* Some targets report exceptions only through the floating environment. */
  if (status == EDOM || (z != z && x == x && y == y))
    *result = 1;
  else if (status == ERANGE || ((z > DBL_MAX || z < -DBL_MAX) && x <= DBL_MAX &&
                                x >= -DBL_MAX && y <= DBL_MAX && y >= -DBL_MAX))
    *result = 2;
  else
    *result = 0;
  return 0;
}
