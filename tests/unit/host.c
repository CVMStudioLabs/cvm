#include "cells.h"

static Word calls, written, seen_address, seen_width;
static int read_port(void *ctx, Word addr, Word width, Word *out) {
  ++*(Word *)ctx;
  seen_address = addr;
  seen_width = width;
  *out = 0xabcdef12u;
  return 0;
}
static int write_port(void *ctx, Word addr, Word width, Word value) {
  ++*(Word *)ctx;
  seen_address = addr;
  seen_width = width;
  written = value;
  return 0;
}
static int sub(void *ctx, const Word *args, Word *result) {
  ++*(Word *)ctx;
  *result = args[0] - args[1];
  return 0;
}
static int fail(void *ctx, const Word *args, Word *result) {
  (void)args;
  ++*(Word *)ctx;
  *result = 42;
  return -1;
}
static const CvmNative functions[] = {{2, sub}, {0, fail}, {0, NULL}};
static const CvmRegion ports[] = {{64, 69, read_port, write_port},
                                  {0xfffffffcU, 0xffffffffU, read_port, NULL}};
static CvmHost host = {&calls, functions, 3, ports, 2};

CASE(native_order) {
  bindings = &host;
  cell(ENTER, 2, 0, 0);
  cell(IMM, 0, 5, 0);
  cell(IMM, 1, 8, 0);
  cell(PUSH, 0, 0, 0);
  cell(PUSH, 1, 0, 0);
  cell(NATIVE, 1, 0, 2);
  cell(RET, 1, 0, 0);
  OK2(0xfffffffdU);
  CHECK(calls == 1);
  return 0;
}
CASE(native_bad_push_count) {
  bindings = &host;
  cell(ENTER, 1, 0, 0);
  cell(PUSH, 0, 0, 0);
  cell(NATIVE, 0, 0, 2);
  FAIL2("invalid native argument count");
  CHECK(!calls);
  return 0;
}
CASE(native_failure) {
  bindings = &host;
  cell(ENTER, 1, 0, 0);
  cell(IMM, 0, 9, 0);
  cell(NATIVE, 0, 1, 0);
  FAIL2("native call failed");
  CHECK(calls == 1 && regs[0] == 9);
  return 0;
}
CASE(native_hole) {
  bindings = &host;
  cell(ENTER, 1, 0, 0);
  cell(NATIVE, 0, 2, 0);
  FAIL2("unbound native function");
  return 0;
}
CASE(native_unknown) {
  bindings = &host;
  cell(ENTER, 1, 0, 0);
  cell(NATIVE, 0, 255, 0);
  FAIL2("unbound native function");
  return 0;
}
CASE(native_destination) {
  bindings = &host;
  cell(ENTER, 1, 0, 0);
  cell(NATIVE, 1, 1, 0);
  FAIL2("invalid register");
  CHECK(!calls);
  return 0;
}
CASE(missing_table) {
  host.natives = NULL;
  bindings = &host;
  ENTER4();
  TRAP("invalid host table");
  return 0;
}
CASE(region_in_ram) {
  const CvmRegion bad = {63, 64, read_port, NULL};
  host.regions = &bad;
  host.region_count = 1;
  bindings = &host;
  ENTER4();
  TRAP("invalid MMIO region");
  return 0;
}
CASE(overlapping_regions) {
  const CvmRegion bad[] = {{64, 67, read_port, NULL},
                           {67, 72, NULL, write_port}};
  host.regions = bad;
  bindings = &host;
  ENTER4();
  TRAP("invalid MMIO region");
  return 0;
}
static int load_port(Word addr, Word width, Word result, const char *error) {
  bindings = &host;
  ENTER4();
  IMM_R(1, addr);
  emit(LOAD, 1, 1, width);
  RET_R(1);
  CHECK(expect(LENGTH, error, result) == 0);
  if (error) {
    CHECK(!calls && regs[1] == addr);
  } else {
    CHECK(calls == 1 && seen_address == addr && seen_width == width);
  }
  return 0;
}
CASE(byte_read) { return load_port(65, 1, 0x12, NULL); }
CASE(short_read) { return load_port(68, 2, 0xef12, NULL); }
CASE(top_word) { return load_port(0xfffffffcU, 4, 0xabcdef12U, NULL); }
CASE(unaligned) { return load_port(65, 2, 0, "invalid MMIO access"); }
CASE(straddles_end) { return load_port(68, 4, 0, "invalid MMIO access"); }
CASE(straddles_ram) { return load_port(63, 2, 0, "invalid memory access"); }
CASE(unmapped) { return load_port(72, 1, 0, "invalid memory access"); }
CASE(bad_width) { return load_port(64, 3, 0, "invalid width"); }
CASE(write_masks_value) {
  bindings = &host;
  ENTER4();
  IMM_R(1, 64);
  IMM_R(2, 0xabcd0123U);
  emit(STORE, 2, 1, 2);
  RET_R(2);
  RESULT(0xabcd0123U);
  CHECK(calls == 1 && seen_address == 64 && seen_width == 2 &&
        written == 0x123);
  return 0;
}
CASE(readonly) {
  bindings = &host;
  ENTER4();
  IMM_R(1, 0xffffffffU);
  emit(STORE, 0, 1, 1);
  TRAP("MMIO write denied");
  CHECK(!calls);
  return 0;
}
CASE(no_bulk_access) {
  bindings = &host;
  ENTER4();
  IMM_R(1, 64);
  IMM_R(2, 1);
  emit(FILL, 1, 0, 2);
  TRAP("invalid memory access");
  CHECK(!calls);
  return 0;
}
CASE(write_only) {
  const CvmRegion output = {64, 67, NULL, write_port};
  host.regions = &output;
  host.region_count = 1;
  return load_port(64, 4, 0, "MMIO read denied");
}
CASE(no_device_copy) {
  bindings = &host;
  ENTER4();
  IMM_R(0, 16);
  IMM_R(1, 64);
  IMM_R(2, 1);
  emit(COPY, 0, 1, 2);
  TRAP("invalid memory access");
  CHECK(!calls);
  return 0;
}

static int terminate_guest(void *ctx, const Word *args, Word *result) {
  ++*(Word *)ctx;
  *result = args[0];
  return CVM_NATIVE_HALT;
}

CASE(native_halt) {
  static const CvmNative service = {1, terminate_guest};
  static const CvmHost terminating = {&calls, &service, 1, NULL, 0};
  bindings = &terminating;
  cell(ENTER, 1, 0, 0);
  cell(IMM, 0, 42, 0);
  cell(PUSH, 0, 0, 0);
  cell(NATIVE, 0, 0, 1);
  cell(IMM, 0, 1, 0);
  cell(RET, 0, 0, 0);
  OK2(42);
  CHECK(calls == 1);
  return 0;
}
