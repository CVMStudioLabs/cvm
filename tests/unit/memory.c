#include "fixture.h"

static int store_width(Word width, Word expected) {
  ENTER4();
  IMM_R(0, 0xfedcba98U);
  IMM_R(1, 19);
  emit(STORE, 0, 1, width);
  emit(LOAD, 2, 1, width);
  RET_R(2);
  RESULT(expected);
  CHECK(memcmp(memory + 19, "\230\272\334\376", width) == 0);
  CHECK(memory[18] == 0xa5 && memory[19 + width] == 0xa5);
  return 0;
}
CASE(byte_width) { return store_width(1, 0x98U); }
CASE(half_width) { return store_width(2, 0xba98U); }
CASE(word_width) { return store_width(4, 0xfedcba98U); }
CASE(data_reload) {
  image[20] = 9;
  ENTER4();
  IMM_R(0, 4);
  emit(LOAD, 1, 0, 1);
  RET_R(1);
  RESULT(9);
  memory[4] = 42;
  RESULT(9);
  return 0;
}
CASE(end_of_memory) {
  ENTER4();
  IMM_R(1, 60);
  IMM_R(2, 123);
  emit(STORE, 2, 1, 4);
  emit(LOAD, 1, 1, 4);
  RET_R(1);
  RESULT(123);
  return 0;
}
CASE(local_address) {
  emit(ENTER, 1, 0, 12);
  emit(LOCAL, 0, 4, 0);
  RET_R(0);
  RESULT(24);
  return 0;
}
CASE(fill_low_byte) {
  ENTER4();
  IMM_R(0, 17);
  IMM_R(1, 0x1234);
  IMM_R(2, 3);
  emit(FILL, 0, 1, 2);
  RET_R(0);
  RESULT(17);
  CHECK(memcmp(memory + 16, "\245444\245", 5) == 0);
  return 0;
}
static int overlap(Word dst, Word src, const char *expected) {
  memcpy(memory + 20, "abcdef", 6);
  ENTER4();
  IMM_R(0, dst);
  IMM_R(1, src);
  IMM_R(2, 4);
  emit(COPY, 0, 1, 2);
  RET_R(0);
  RESULT(dst);
  CHECK(memcmp(memory + 20, expected, 6) == 0);
  return 0;
}
CASE(copy_forward) { return overlap(20, 22, "cdefef"); }
CASE(copy_backward) { return overlap(22, 20, "ababcd"); }
CASE(copy_self) { return overlap(20, 20, "abcdef"); }
CASE(copy_zero) {
  ENTER4();
  IMM_R(0, 64);
  IMM_R(1, 64);
  IMM_R(2, 0);
  emit(COPY, 0, 1, 2);
  RET_R(2);
  RESULT(0);
  return 0;
}
static int bad_access(Word op, Word addr, Word width, const char *msg) {
  ENTER4();
  IMM_R(0, addr);
  emit(op, 1, 0, width);
  TRAP(msg);
  CHECK(memory[63] == 0xa5);
  return 0;
}
CASE(load_null) { return bad_access(LOAD, 0, 1, "invalid memory access"); }
CASE(store_null) { return bad_access(STORE, 0, 1, "invalid memory access"); }
CASE(load_past_end) { return bad_access(LOAD, 61, 4, "invalid memory access"); }
CASE(store_past_end) {
  return bad_access(STORE, 63, 2, "invalid memory access");
}
CASE(wrapped_address) {
  return bad_access(LOAD, (Word)-1, 4, "invalid memory access");
}
CASE(load_width) { return bad_access(LOAD, 16, 3, "invalid width"); }
CASE(store_width_zero) { return bad_access(STORE, 16, 0, "invalid width"); }
CASE(bad_local) {
  ENTER4();
  emit(LOCAL, 0, 17, 0);
  TRAP("invalid local");
  return 0;
}
static int bad_block(Word op, Word dst, Word src, Word len) {
  ENTER4();
  IMM_R(0, dst);
  IMM_R(1, src);
  IMM_R(2, len);
  emit(op, 0, 1, 2);
  TRAP("invalid memory access");
  CHECK(memory[63] == 0xa5 && memory[16] == 0xa5);
  return 0;
}
CASE(copy_source_bounds) { return bad_block(COPY, 16, 63, 2); }
CASE(copy_dest_bounds) { return bad_block(COPY, 63, 16, 2); }
CASE(fill_wrap) { return bad_block(FILL, 16, 0, (Word)-1); }
CASE(copy_null_source) { return bad_block(COPY, 16, 0, 1); }
CASE(copy_null_dest) { return bad_block(COPY, 0, 16, 1); }
CASE(copy_source_outside) { return bad_block(COPY, 16, 65, 0); }
CASE(fill_outside) { return bad_block(FILL, 65, 1, 0); }
