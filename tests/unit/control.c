#include "fixture.h"
#include "profile.h"
CASE(move_word) {
  ENTER4();
  IMM_R(3, 0xff001122U);
  emit(MOV, 0, 3, 0);
  RET_R(0);
  RESULT(0xff001122U);
  return 0;
}
CASE(zero_registers) {
  ENTER4();
  RET_R(3);
  RESULT(0);
  return 0;
}
CASE(jump) {
  ENTER4();
  emit(JMP, 4, 0, 0);
  IMM_R(0, 1);
  RET_R(0);
  RESULT(0);
  return 0;
}
static int branch(Word cond, Word expected) {
  ENTER4();
  IMM_R(1, cond);
  emit(JNZ, 1, 5, 0);
  IMM_R(0, 10);
  RET_R(0);
  RESULT(expected);
  return 0;
}
CASE(branch_taken) { return branch(0x80000000U, 0); }
CASE(branch_not_taken) { return branch(0, 10); }
CASE(argument_order) {
  ENTER4();
  IMM_R(0, 12);
  IMM_R(1, 5);
  emit(PUSH, 0, 0, 0);
  emit(PUSH, 1, 0, 0);
  IMM_R(2, 9);
  emit(CALL, 2, 2, 0);
  RET_R(2);
  emit(ENTER, 3, 2, 0);
  emit(SUB, 2, 0, 1);
  RET_R(2);
  RESULT(7);
  return 0;
}
CASE(restore_caller) {
  emit(ENTER, 4, 0, 8);
  IMM_R(0, 7);
  IMM_R(1, 8);
  emit(CALL, 2, 1, 0);
  emit(LOCAL, 3, 4, 0);
  emit(ADD, 0, 0, 3);
  RET_R(0);
  emit(ENTER, 1, 0, 20);
  IMM_R(0, 42);
  RET_R(0);
  RESULT(27);
  CHECK(regs[2] == 42);
  return 0;
}
CASE(nested_return) {
  ENTER4();
  IMM_R(0, 5);
  emit(CALL, 1, 0, 0);
  RET_R(1);
  ENTER4();
  IMM_R(0, 10);
  emit(CALL, 1, 0, 0);
  emit(ADD, 2, 1, 1);
  RET_R(2);
  ENTER4();
  IMM_R(3, 21);
  RET_R(3);
  RESULT(42);
  return 0;
}
CASE(exact_limits) {
  vm.frame_count = 1;
  emit(ENTER, 15, 0, 47);
  IMM_R(0, 5);
  emit(CALL, 1, 0, 0);
  RET_R(1);
  emit(ENTER, 1, 0, 1);
  RET_R(0);
  RESULT(0);
  return 0;
}
CASE(register_overflow) {
  emit(ENTER, 17, 0, 0);
  TRAP("stack exhausted");
  return 0;
}
CASE(local_overflow) {
  emit(ENTER, 1, 0, 49);
  TRAP("stack exhausted");
  return 0;
}
CASE(frame_overflow) {
  vm.frame_count = 1;
  ENTER4();
  IMM_R(0, 1);
  emit(CALL, 1, 0, 0);
  TRAP("call stack exhausted");
  return 0;
}
CASE(argument_overflow) {
  emit(ENTER, 16, 0, 0);
  emit(PUSH, 0, 0, 0);
  TRAP("too many arguments");
  return 0;
}
CASE(unconsumed_argument) {
  ENTER4();
  emit(PUSH, 0, 0, 0);
  RET_R(0);
  TRAP("unused arguments");
  return 0;
}
CASE(argument_mismatch) {
  ENTER4();
  IMM_R(0, 4);
  emit(CALL, 0, 0, 0);
  emit(ENTER, 2, 1, 0);
  TRAP("invalid argument count");
  return 0;
}
CASE(empty_frame) {
  emit(ENTER, 0, 0, 0);
  TRAP("invalid argument count");
  return 0;
}
CASE(call_into_body) {
  ENTER4();
  IMM_R(0, 2);
  emit(CALL, 0, 0, 0);
  TRAP("invalid function entry");
  return 0;
}
CASE(fallthrough_entry) {
  ENTER4();
  ENTER4();
  TRAP("invalid function entry");
  return 0;
}
CASE(jump_past_end) {
  ENTER4();
  emit(JMP, 3, 0, 0);
  TRAP("invalid instruction address");
  return 0;
}
/** Verify register traps precede width, address and host I/O checks. */
static int invalid_operand(Word op, Word b, Word c) {
  CvmProfile profile = {0};
  const char *err;
  ENTER4();
  emit(op, 0, b, c);
  RET_R(0);
  TRAP("invalid register");
  err = cvm_run_profile(&vm, image, LENGTH, &profile);
  CHECK(err && strcmp(err, "invalid register") == 0);
  CHECK(profile.instructions == 2 && profile.opcodes[op] == 1);
  return 0;
}
CASE(load_bad_base) { return invalid_operand(LOAD, 4, 3); }
CASE(store_bad_base) { return invalid_operand(STORE, 4, 3); }
CASE(copy_bad_source) { return invalid_operand(COPY, 4, 1); }
CASE(copy_bad_length) { return invalid_operand(COPY, 1, 4); }
CASE(fill_bad_value) { return invalid_operand(FILL, 4, 1); }
CASE(call_bad_target) { return invalid_operand(CALL, 4, 0); }
CASE(out_bad_source) { return invalid_operand(OUT, 4, 0); }
CASE(puts_bad_source) { return invalid_operand(PUTS, 4, 0); }
CASE(bad_destination) {
  ENTER4();
  IMM_R(4, 42);
  TRAP("invalid register");
  return 0;
}
CASE(bad_source) {
  ENTER4();
  emit(MOV, 0, 4, 0);
  TRAP("invalid register");
  return 0;
}
CASE(bad_alu_operand) {
  ENTER4();
  emit(ADD, 0, 1, 4);
  TRAP("invalid register");
  return 0;
}
CASE(bad_block_register) {
  ENTER4();
  emit(FILL, 0, 1, 4);
  TRAP("invalid register");
  return 0;
}
CASE(bad_alu_destination) {
  ENTER4();
  emit(ADD, 4, 0, 1);
  TRAP("invalid register");
  return 0;
}
CASE(bad_alu_left) {
  ENTER4();
  emit(ADD, 0, 4, 1);
  TRAP("invalid register");
  return 0;
}
CASE(arguments_exceed_frame) {
  ENTER4();
  emit(PUSH, 0, 0, 0);
  emit(PUSH, 1, 0, 0);
  IMM_R(2, 6);
  emit(CALL, 0, 2, 0);
  emit(ENTER, 1, 2, 0);
  TRAP("invalid argument count");
  return 0;
}

CASE(slice_resume) {
  CvmState s;
  Word done;
  ENTER4();
  IMM_R(0, 42);
  RET_R(0);
  CHECK(cvm_start(&s, &vm, image, LENGTH) == CVM_READY);
  CHECK(!cvm_verify(&s));
  CHECK(cvm_slice(&s, 0, &done) == CVM_READY && done == 0);
  CHECK(cvm_slice(&s, 2, &done) == CVM_READY && done == 2);
  CHECK(cvm_slice(&s, 2, &done) == CVM_HALTED && done == 1 && vm.result == 42);
  CHECK(cvm_slice(&s, 9, &done) == CVM_HALTED && done == 0);
  return 0;
}

CASE(slice_fault) {
  CvmState s;
  Word done;
  ENTER4();
  emit(JMP, 999, 0, 0);
  CHECK(cvm_start(&s, &vm, image, LENGTH) == CVM_READY);
  CHECK(cvm_verify(&s) != NULL);
  CHECK(cvm_slice(&s, 5, &done) == CVM_TRAPPED && done == 3);
  CHECK(cvm_slice(&s, 1, &done) == CVM_TRAPPED && done == 0);
  return 0;
}
