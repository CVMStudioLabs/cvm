#include "fixture.h"
CASE(short_header) {
  CHECK(expect(15, "bad magic", 0) == 0);
  return 0;
}
CASE(version) {
  image[3] = '3';
  TRAP("bad magic");
  return 0;
}
CASE(truncated_data) {
  CHECK(expect(31, "invalid image size", 0) == 0);
  return 0;
}
CASE(truncated_code) {
  CHECK(expect(LENGTH - 1, "invalid image size", 0) == 0);
  return 0;
}
CASE(trailing_byte) {
  CHECK(expect(LENGTH + 1, "invalid image size", 0) == 0);
  return 0;
}
CASE(data_too_small) {
  put_word(image + 8, 0);
  TRAP("invalid image size");
  return 0;
}
CASE(data_too_large) {
  vm.memory_size = 15;
  TRAP("invalid image size");
  return 0;
}
CASE(oversize_code) {
  put_word(image + 12, 0x10000001U);
  TRAP("invalid image size");
  return 0;
}
CASE(bad_entry) {
  put_word(image + 4, 0xffffffffU);
  TRAP("invalid instruction address");
  return 0;
}
CASE(missing_enter) {
  RET_R(0);
  TRAP("invalid function entry");
  return 0;
}
CASE(unknown_opcode) {
  ENTER4();
  emit(255, 0, 0, 0);
  TRAP("unknown opcode");
  return 0;
}
CASE(wire_format) {
  /* Frozen CVM1 opcode numbers catch accidental renumbering. */
  emit(0, 1, 0, 0);
  emit(1, 0, 0x12345678U, 0);
  emit(31, 0, 0, 0);
  RESULT(0x12345678U);
  return 0;
}
static int corrupt_magic(int index) {
  image[index] = 0;
  TRAP("bad magic");
  return 0;
}
CASE(magic_c) { return corrupt_magic(0); }
CASE(magic_v) { return corrupt_magic(1); }
CASE(magic_m) { return corrupt_magic(2); }

CASE(cell_preserves_data) {
  CvmState s;
  emit(ENTER, 1, 0, 0);
  emit(IMM, 0, 42, 0);
  emit(RET, 0, 0, 0);
  CHECK(!cvm_start_cell(&s, &vm, image, LENGTH, NULL, 0));
  CHECK(cvm_slice(&s, 8, NULL) == CVM_HALTED && vm.result == 42);
  memory[9] = 17;
  CHECK(!cvm_start_cell(&s, &vm, image, LENGTH, NULL, 16));
  CHECK(memory[9] == 17 && s.pc == 1 && !s.depth && !vm.result);
  CHECK(cvm_start_cell(&s, &vm, image, LENGTH, NULL, 20));
  put_word(image + 4, 2);
  CHECK(cvm_start_cell(&s, &vm, image, LENGTH, NULL, 0));
  CHECK(memory[9] == 17 && s.pc == 1);
  return 0;
}
