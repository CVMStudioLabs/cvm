#include "cells.h"
#include "profile.h"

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
/** ENTER must preserve the argument but clear both ends of a reused window. */
CASE(call_reused_window) {
  cell(ENTER, 2, 0, 0);
  cell(IMM, 0, 42, 0);
  cell(CALL1, 1, 6, 0);
  cell(CALL1, 0, 10, 1);
  cell(RET, 0, 0, 0);
  cell(ENTER, 6, 1, 0);
  cell(IMM, 1, 7, 0);
  cell(IMM, 5, 9, 0);
  cell(RET, 0, 0, 0);
  cell(ENTER, 6, 1, 0);
  cell(ADD, 0, 0, 1);
  cell(ADD, 0, 0, 5);
  cell(RET, 0, 0, 0);
  OK2(42);
  CHECK(regs[1] == 42 && regs[8] == 0xa5a5a5a5U);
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

/** Confirm immediate forms retain their opcode identity during profiling. */
CASE(arithmetic_immediates) {
  CvmProfile profile = {0};
  cell(ENTER, 1, 0, 0);
  cell(SUBI, 0, 0, 1);
  cell(MULI, 0, 0, 255);
  cell(ADDI, 0, 0, 254);
  cell(RET, 0, 0, 0);
  OK2(0xffffffffU);
  CHECK(!cvm_run_profile(&vm, image, SIZE2, &profile));
  CHECK(vm.result == 0xffffffffU && profile.instructions == 5);
  CHECK(profile.opcodes[ADDI] == 1 && profile.opcodes[SUBI] == 1 &&
        profile.opcodes[MULI] == 1);
  return 0;
}
CASE(sub_right_alias) {
  cell(ENTER, 2, 0, 0);
  cell(IMM, 0, 7, 0);
  cell(IMM, 1, 10, 0);
  cell(SUB, 1, 0, 1);
  cell(RET, 1, 0, 0);
  OK2(0xfffffffdU);
  return 0;
}
CASE(mul_all_alias) {
  cell(ENTER, 1, 0, 0);
  cell(IMM, 0, 13, 0);
  cell(MUL, 0, 0, 0);
  cell(RET, 0, 0, 0);
  OK2(169);
  return 0;
}
CASE(mul_bad_right) {
  cell(ENTER, 1, 0, 0);
  cell(MUL, 0, 0, 1);
  FAIL2("invalid register");
  return 0;
}
CASE(subi_bad_left) {
  cell(ENTER, 1, 0, 0);
  cell(SUBI, 0, 1, 255);
  FAIL2("invalid register");
  return 0;
}
