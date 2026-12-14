#include "fixture.h"
#define HIGH 0x80000000U
#define MAX32 0xffffffffU

static int alu(Word op, Word x, Word y, Word result, const char *trap) {
  ENTER4();
  IMM_R(0, x);
  IMM_R(1, y);
  emit(op, 0, 0, 1);
  RET_R(0);
  return expect(LENGTH, trap, result);
}
#define ALU(name, op, x, y, z)                                                 \
  CASE(name) { return alu(op, x, y, z, NULL); }
#define ERROR_CASE(name, op, y, msg)                                           \
  CASE(name) { return alu(op, 1, y, 0, msg); }
ALU(add_wrap, ADD, MAX32, 1, 0)
ALU(sub_underflow, SUB, 0, 1, MAX32)
ALU(mul_low_word, MUL, 0x80000003U, 2, 6)
ALU(unsigned_div, UDIV, MAX32, 2, 0x7fffffffU)
ALU(unsigned_rem, UREM, MAX32, 10, 5)
ALU(div_negative_left, SDIV, -17, 5, -3)
ALU(div_negative_right, SDIV, 17, -5, -3)
ALU(div_both_negative, SDIV, -17, -5, 3)
ALU(div_int_min, SDIV, HIGH, -1, HIGH)
ALU(rem_negative_left, SREM, -17, 5, -2)
ALU(rem_negative_right, SREM, 17, -5, 2)
ALU(rem_int_min, SREM, HIGH, -1, 0)
ALU(bit_and, AND, 0xf0U, 0x3cU, 0x30U)
ALU(bit_or, OR, 0xf0U, 0x3cU, 0xfcU)
ALU(bit_xor, XOR, 0xf0U, 0x3cU, 0xccU)
ALU(shift_left, SHL, 3, 31, HIGH)
ALU(shift_logical, SHR, HIGH, 31, 1)
ALU(shift_arithmetic, SAR, HIGH, 31, MAX32)
ALU(shift_positive, SAR, 7, 1, 3)
ALU(shift_zero, SAR, HIGH, 0, HIGH)
ALU(equal, EQ, HIGH, HIGH, 1)
ALU(not_equal, NE, HIGH, 0, 1)
ALU(equal_false, EQ, 0, 1, 0)
ALU(not_equal_false, NE, 1, 1, 0)
ALU(unsigned_less, ULT, HIGH, 1, 0)
ALU(unsigned_equal, ULE, HIGH, HIGH, 1)
ALU(signed_less, SLT, HIGH, 1, 1)
ALU(signed_equal, SLE, HIGH, HIGH, 1)
ALU(strict_signed, SLT, MAX32, MAX32, 0)
ALU(strict_unsigned, ULT, MAX32, MAX32, 0)
ALU(signed_greater, SLE, 0, MAX32, 0)
ALU(unsigned_greater, ULE, MAX32, 0, 0)
ERROR_CASE(shl_32, SHL, 32, "invalid shift")
ERROR_CASE(shr_32, SHR, 32, "invalid shift")
ERROR_CASE(sar_negative, SAR, MAX32, "invalid shift")
ERROR_CASE(udiv_zero, UDIV, 0, "division by zero")
ERROR_CASE(sdiv_zero, SDIV, 0, "division by zero")
ERROR_CASE(urem_zero, UREM, 0, "division by zero")
ERROR_CASE(srem_zero, SREM, 0, "division by zero")
