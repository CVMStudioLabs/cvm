#include "fixture.h"
typedef struct {
  unsigned char bytes[8];
  int n, limit;
} Buffer;
static Buffer buffer;
static int read_byte(void *ctx) {
  Buffer *b = ctx;
  return b->n < b->limit ? b->bytes[b->n++] : -1;
}
static int write_byte(int ch, void *ctx) {
  Buffer *b = ctx;
  if (b->n == b->limit)
    return -1;
  b->bytes[b->n++] = (unsigned char)ch;
  return ch;
}
static void setup(int limit) {
  buffer.n = 0;
  buffer.limit = limit;
  vm.input = read_byte;
  vm.output = write_byte;
  vm.context = &buffer;
  ENTER4();
}
CASE(input_byte) {
  setup(1);
  buffer.bytes[0] = 255;
  emit(IN, 0, 0, 0);
  RET_R(0);
  RESULT(255);
  CHECK(buffer.n == 1);
  return 0;
}
CASE(input_eof) {
  setup(0);
  emit(IN, 1, 0, 0);
  RET_R(1);
  RESULT(-1);
  return 0;
}
CASE(no_input) {
  ENTER4();
  emit(IN, 1, 0, 0);
  RET_R(1);
  RESULT(-1);
  return 0;
}
CASE(output_byte) {
  setup(1);
  IMM_R(1, 0x1234);
  emit(OUT, 1, 1, 0);
  RET_R(1);
  RESULT(0x34);
  CHECK(buffer.n == 1 && buffer.bytes[0] == 0x34);
  return 0;
}
CASE(output_failure) {
  setup(0);
  emit(OUT, 0, 1, 0);
  RET_R(0);
  RESULT(-1);
  return 0;
}
CASE(no_output) {
  ENTER4();
  emit(OUT, 0, 1, 0);
  RET_R(0);
  RESULT(-1);
  return 0;
}
static void string_program(int limit) {
  setup(limit);
  memcpy(memory + 61, "hi", 3);
  IMM_R(1, 61);
  emit(PUTS, 0, 1, 0);
  RET_R(0);
}
CASE(puts_line) {
  string_program(3);
  RESULT(0);
  CHECK(buffer.n == 3 && memcmp(buffer.bytes, "hi\n", 3) == 0);
  return 0;
}
CASE(puts_body_failure) {
  string_program(1);
  RESULT(-1);
  CHECK(buffer.n == 1);
  return 0;
}
CASE(puts_newline_failure) {
  string_program(2);
  RESULT(-1);
  CHECK(buffer.n == 2);
  return 0;
}
CASE(puts_no_output) {
  string_program(3);
  vm.output = NULL;
  RESULT(-1);
  return 0;
}
CASE(puts_missing_nul) {
  string_program(3);
  memory[63] = '!';
  TRAP("unterminated string");
  CHECK(buffer.n == 0);
  return 0;
}
CASE(puts_null) {
  setup(3);
  emit(PUTS, 0, 1, 0);
  TRAP("invalid memory access");
  return 0;
}
static int bad_string(Word address) {
  setup(3);
  IMM_R(1, address);
  emit(PUTS, 0, 1, 0);
  TRAP("invalid memory access");
  CHECK(buffer.n == 0);
  return 0;
}
CASE(puts_one_past) { return bad_string(64); }
CASE(puts_outside) { return bad_string(65); }
