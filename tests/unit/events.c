#include "cells.h"
#include "hal/hal.h"

static CvmHal hal;
static CvmEventQueue queue;
static CvmEvent records[3];
static const CvmEvent sample = {0x04030201u, 0x08070605u, 0x0c0b0a09u,
                                0x100f0e0du};

static void setup(void) {
  cvm_hal_init(&hal);
  bindings = &hal.host;
  if (cvm_events_init(&queue, records, 3, NULL) ||
      cvm_hal_events(&hal, &vm, &queue))
    abort();
}

static void poll_at(Word offset) {
  unsigned char *wide;
  cell(ENTER, 2, 0, 0);
  cell(IMM | WIDE, 0, 0, 0);
  cell(PUSH, 0, 0, 0);
  cell(NATIVE, 1, CVM_EVENT_POLL, 1);
  cell(RET, 1, 0, 0);
  wide = image + SIZE2 - 4;
  put_word(wide + 4, offset);
  put_word(wide + 12, 1);
}

#define POLL_RESULT(v) CHECK(expect(SIZE2 + 12, NULL, v) == 0)
#define POLL_TRAP(s) CHECK(expect(SIZE2 + 12, s, 0) == 0)

CASE(empty) {
  setup();
  poll_at(16);
  POLL_RESULT(0);
  CHECK(memory[16] == 0xa5 && memory[31] == 0xa5);
  return 0;
}

CASE(last_valid) {
  Word i;
  setup();
  CHECK(cvm_event_post(&queue, &sample));
  poll_at(48);
  POLL_RESULT(1);
  for (i = 0; i < CVM_EVENT_BYTES; ++i)
    CHECK(memory[48 + i] == i + 1);
  CHECK(memory[47] == 0xa5 && !queue.count);
  return 0;
}

CASE(unaligned) {
  setup();
  CHECK(cvm_event_post(&queue, &sample));
  poll_at(17);
  POLL_RESULT(1);
  CHECK(memory[16] == 0xa5 && memory[17] == 1);
  CHECK(memory[32] == 16 && memory[33] == 0xa5);
  return 0;
}

static int invalid(Word offset) {
  CvmEvent first;
  setup();
  CHECK(cvm_event_post(&queue, &sample));
  poll_at(offset);
  POLL_TRAP("native call failed");
  CHECK(cvm_events_inspect(&queue, NULL, &first) == 1);
  CHECK(first.kind == sample.kind && memory[49] == 0xa5);
  return 0;
}

CASE(null_buffer) { return invalid(0); }
CASE(short_buffer) { return invalid(49); }
CASE(wrapped_address) { return invalid((Word)-8); }
CASE(device_address) { return invalid(CVM_GPIO_OUTPUT); }

CASE(invalid_empty) {
  setup();
  poll_at(64);
  POLL_TRAP("native call failed");
  return 0;
}

CASE(fifo_wrap) {
  CvmEvent e = sample;
  Word i;
  setup();
  poll_at(16);
  for (i = 1; i <= 8; ++i) {
    e.kind = i;
    CHECK(cvm_event_post(&queue, &e));
    if (i >= 3) {
      POLL_RESULT(1);
      CHECK(memory[16] == i - 2);
    }
  }
  POLL_RESULT(1);
  CHECK(memory[16] == 7);
  POLL_RESULT(1);
  CHECK(memory[16] == 8);
  POLL_RESULT(0);
  CHECK(!queue.lost);
  return 0;
}

CASE(drop_newest) {
  Word lost;
  CvmEvent e = sample;
  setup();
  CHECK(!cvm_events_init(&queue, records, 1, NULL));
  CHECK(cvm_event_post(&queue, &e));
  e.kind = 99;
  CHECK(!cvm_event_post(&queue, &e));
  CHECK(cvm_events_inspect(&queue, &lost, &e) == 1);
  CHECK(lost == 1 && e.kind == sample.kind);
  queue.lost = (Word)-2;
  CHECK(!cvm_event_post(&queue, &e));
  CHECK(!cvm_event_post(&queue, &e));
  CHECK(queue.lost == (Word)-1);
  cvm_events_reset(&queue);
  CHECK(!queue.count && !queue.lost && cvm_event_post(&queue, &e));
  return 0;
}

CASE(detach) {
  setup();
  CHECK(cvm_hal_available(&hal, CVM_EVENT_POLL, CVM_DEFAULT_DEVICE));
  CHECK(!cvm_hal_available(&hal, CVM_EVENT_POLL, CVM_BUTTON_USER));
  CHECK(cvm_hal_events(&hal, NULL, &queue));
  CHECK(hal.events == &queue);
  CHECK(!cvm_hal_events(&hal, NULL, NULL));
  CHECK(!cvm_hal_available(&hal, CVM_EVENT_POLL, CVM_DEFAULT_DEVICE));
  poll_at(16);
  POLL_TRAP("unbound native function");
  return 0;
}

static int locked, calls;
static Word lock(void *ctx) {
  if (locked || ctx != &queue)
    abort();
  locked = 1;
  ++calls;
  return 42;
}
static void unlock(void *ctx, Word token) {
  if (!locked || token != 42 || ctx != &queue)
    abort();
  locked = 0;
}

CASE(critical_sections) {
  CvmCritical hooks = {&queue, lock, unlock};
  setup();
  CHECK(!cvm_events_init(&queue, records, 1, &hooks));
  CHECK(cvm_event_post(&queue, &sample));
  CHECK(!cvm_event_post(&queue, &sample));
  CHECK(cvm_events_inspect(&queue, NULL, NULL) == 1);
  poll_at(16);
  POLL_RESULT(1);
  POLL_RESULT(0);
  cvm_events_reset(&queue);
  CHECK(!locked && calls == 6);
  return 0;
}

CASE(invalid_config) {
  CvmCritical hooks = {&queue, lock, NULL};
  setup();
  CHECK(cvm_events_init(&queue, records, 1, &hooks));
  CHECK(cvm_events_init(&queue, NULL, 1, NULL));
  CHECK(cvm_events_init(&queue, records, 0, NULL));
  CHECK(queue.capacity == 3);
  return 0;
}

CASE(snapshot_wrap) {
  CvmEvent e = sample, out[3];
  Word i, lost;
  setup();
  poll_at(16);
  for (i = 1; i <= 3; ++i) {
    e.value = i;
    CHECK(cvm_event_post(&queue, &e));
  }
  POLL_RESULT(1);
  e.value = 4;
  CHECK(cvm_event_post(&queue, &e));
  CHECK(!cvm_event_post(&queue, &sample));
  CHECK(cvm_events_snapshot(&queue, &lost, out, 3) == 3);
  CHECK(lost == 1);
  for (i = 0; i < 3; ++i)
    CHECK(out[i].value == i + 2);
  POLL_RESULT(1);
  CHECK(memory[24] == 2 && queue.count == 2);
  return 0;
}

CASE(snapshot_limit) {
  CvmCritical hooks = {&queue, lock, unlock};
  CvmEvent out[2];
  setup();
  CHECK(!cvm_events_init(&queue, records, 3, &hooks));
  CHECK(cvm_event_post(&queue, &sample));
  CHECK(cvm_event_post(&queue, &sample));
  out[0].value = out[1].value = 0;
  CHECK(cvm_events_snapshot(&queue, NULL, out, 0) == 2);
  CHECK(!out[0].value);
  CHECK(cvm_events_snapshot(&queue, NULL, out, 1) == 2);
  CHECK(out[0].value == sample.value && !out[1].value);
  CHECK(!locked && calls == 4);
  return 0;
}
