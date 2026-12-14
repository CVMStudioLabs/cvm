#include "fixture.h"

/* Encode independently of the linker. The fixture reserves instruction 0. */
static void cell(Word op, Word a, Word b, Word c) {
  image[3] = '2';
  put_word(image + 32 + 4 * pc++, op | a << 8 | b << 16 | c << 24);
  put_word(image + 12, pc);
}
#define SIZE2 (36u + 4 * pc)
#define FAIL2(s) CHECK(expect(SIZE2, s, 0) == 0)
#define OK2(v) CHECK(expect(SIZE2, NULL, v) == 0)

CASE(compact_wire) {
  cell(0, 1, 0, 0);
  cell(35, 0, 0, 255);
  cell(31, 0, 0, 0);
  OK2(255);
  return 0;
}
CASE(wide_literal) {
  unsigned char *p;
  cell(ENTER, 1, 0, 0);
  cell(ADDI | WIDE, 0, 0, 0);
  cell(RET, 0, 0, 0);
  p = image + SIZE2 - 4;
  put_word(p + 8, 0xfffffffeU);
  put_word(p + 12, 1);
  CHECK(expect(SIZE2 + 12, NULL, 0xfffffffeU) == 0);
  return 0;
}
CASE(bad_index) {
  cell(WIDE | ENTER, 255, 255, 255);
  FAIL2("invalid wide operand");
  return 0;
}
CASE(bad_count) {
  cell(ENTER, 1, 0, 0);
  put_word(image + SIZE2 - 4, 0xffffffffU);
  FAIL2("invalid image size");
  return 0;
}
CASE(missing_table) {
  cell(ENTER, 1, 0, 0);
  put_word(image + SIZE2 - 4, 1);
  FAIL2("invalid image size");
  return 0;
}
CASE(legacy_rejects_extended) {
  ENTER4();
  emit(ADDI, 0, 0, 1);
  TRAP("unknown opcode");
  return 0;
}
CASE(shift_trap) {
  cell(ENTER, 1, 0, 0);
  cell(SHLI, 0, 0, 32);
  FAIL2("invalid shift");
  return 0;
}
CASE(divide_trap) {
  cell(ENTER, 1, 0, 0);
  cell(UDIVI, 0, 0, 0);
  FAIL2("division by zero");
  return 0;
}
CASE(call_alias) {
  cell(ENTER, 1, 0, 0);
  cell(IMM, 0, 41, 0);
  cell(CALL1, 0, 5, 0);
  cell(RET, 0, 0, 0);
  cell(ENTER, 1, 1, 0);
  cell(ADDI, 0, 0, 1);
  cell(RET, 0, 0, 0);
  OK2(42);
  return 0;
}
CASE(call_overflow) {
  cell(ENTER, 16, 0, 0);
  cell(CALL1, 0, 1, 0);
  FAIL2("too many arguments");
  return 0;
}
CASE(call_pending) {
  cell(ENTER, 1, 0, 0);
  cell(PUSH, 0, 0, 0);
  cell(CALL1, 0, 1, 0);
  FAIL2("unused arguments");
  return 0;
}
CASE(call_invalid_source) {
  cell(ENTER, 1, 0, 0);
  cell(CALL1, 0, 1, 1);
  FAIL2("invalid register");
  return 0;
}
CASE(direct_missing_enter) {
  cell(ENTER, 1, 0, 0);
  cell(CALLD, 0, 3, 0);
  cell(RET, 0, 0, 0);
  FAIL2("invalid function entry");
  return 0;
}
CASE(branch_signedness) {
  cell(ENTER, 1, 0, 0);
  cell(SUBI, 0, 0, 1);
  cell(BGEI, 0, 5, 2);
  cell(BGEUI, 0, 6, 2);
  cell(IMM, 0, 0, 0);
  cell(RET, 0, 0, 0);
  OK2(0xffffffffU);
  return 0;
}
