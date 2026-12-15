#include "hal.h"

int cvm_events_init(CvmEventQueue *q, CvmEvent *records, size_t capacity,
                    const CvmCritical *critical) {
  static const CvmEventQueue empty = {0};
  if (!q || !records || !capacity || capacity > (size_t)-1 / sizeof *records ||
      (critical && (!critical->enter || !critical->leave)))
    return -1;
  *q = empty;
  q->records = records;
  q->capacity = capacity;
  if (critical)
    q->critical = *critical;
  return 0;
}

static Word enter(CvmEventQueue *q) {
  return q->critical.enter ? q->critical.enter(q->critical.context) : 0;
}

static void leave(CvmEventQueue *q, Word token) {
  if (q->critical.leave)
    q->critical.leave(q->critical.context, token);
}

void cvm_events_reset(CvmEventQueue *q) {
  Word token = enter(q);
  q->head = q->tail = q->count = 0;
  q->lost = 0;
  leave(q, token);
}

int cvm_event_post(CvmEventQueue *q, const CvmEvent *event) {
  Word token = enter(q);
  int accepted = q->count < q->capacity;
  if (accepted) {
    q->records[q->tail] = *event;
    if (++q->tail == q->capacity)
      q->tail = 0;
    ++q->count;
  } else if (q->lost != (Word)-1)
    ++q->lost;
  leave(q, token);
  return accepted;
}

size_t cvm_events_inspect(CvmEventQueue *q, Word *lost, CvmEvent *oldest) {
  return cvm_events_snapshot(q, lost, oldest, oldest ? 1 : 0);
}

size_t cvm_events_snapshot(CvmEventQueue *q, Word *lost, CvmEvent *out,
                           size_t capacity) {
  Word token = enter(q);
  size_t count = q->count, index = q->head, i;
  if (lost)
    *lost = q->lost;
  for (i = 0; out && i < capacity && i < count; ++i) {
    out[i] = q->records[index];
    if (++index == q->capacity)
      index = 0;
  }
  leave(q, token);
  return count;
}

static void put32(unsigned char *p, Word value) {
  int i;
  for (i = 0; i < 4; ++i) {
    p[i] = (unsigned char)value;
    value >>= 8;
  }
}

static int poll_event(void *ctx, const Word *args, Word *result) {
  CvmHal *hal = ctx;
  const Cvm *vm = hal->event_vm;
  CvmEventQueue *q = hal->events;
  Word offset = args[0], token;
  CvmEvent event;
  unsigned char *p;

  /* Validate even on an empty queue. Never route a copy through MMIO. */
  if (!offset || offset > vm->memory_size ||
      CVM_EVENT_BYTES > vm->memory_size - offset)
    return -1;
  token = enter(q);
  if (!q->count) {
    leave(q, token);
    *result = 0;
    return 0;
  }
  event = q->records[q->head];
  if (++q->head == q->capacity)
    q->head = 0;
  --q->count;
  leave(q, token);

  p = vm->memory + offset;
  put32(p, event.kind);
  put32(p + 4, event.source);
  put32(p + 8, event.value);
  put32(p + 12, event.timestamp_ms);
  *result = 1;
  return 0;
}

int cvm_hal_events(CvmHal *hal, const Cvm *vm, CvmEventQueue *queue) {
  if (queue && (!vm || !vm->memory || !queue->records || !queue->capacity))
    return -1;
  hal->events = queue;
  hal->event_vm = queue ? vm : NULL;
  hal->services[CVM_EVENT_POLL].arity = 1;
  hal->services[CVM_EVENT_POLL].call = queue ? poll_event : NULL;
  return 0;
}
