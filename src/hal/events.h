/** @file
 * @brief Fixed-capacity queue for events posted by native drivers.
 */
#ifndef CVM_EVENTS_H
#define CVM_EVENTS_H
#include "../cvm.h"

typedef struct {
  Word kind, source, value, timestamp_ms;
} CvmEvent;

/** Both hooks must be safe in every producer and consumer context.
   The token lets an embedded driver restore the previous interrupt mask. */
typedef struct {
  void *context;
  Word (*enter)(void *);
  void (*leave)(void *, Word token);
} CvmCritical;

typedef struct {
  CvmEvent *records;
  size_t capacity, head, tail, count;
  Word lost;
  CvmCritical critical;
} CvmEventQueue;

/** Initialize before enabling producers. NULL hooks require external exclusion. */
int cvm_events_init(CvmEventQueue *queue, CvmEvent *records, size_t capacity,
                    const CvmCritical *critical);
/** Returns 1 if queued, 0 if dropped. */
int cvm_event_post(CvmEventQueue *queue, const CvmEvent *event);
/** Return the pending count and optionally copy the loss count and oldest
   event. The oldest destination stays untouched when empty. */
size_t cvm_events_inspect(CvmEventQueue *queue, Word *lost, CvmEvent *oldest);
/** Copy up to capacity records in FIFO order under one critical section.
   Returns the total pending count, which may exceed the number copied. */
size_t cvm_events_snapshot(CvmEventQueue *queue, Word *lost, CvmEvent *out,
                           size_t capacity);
/** Discard pending events and reset the loss counter under the queue lock. */
void cvm_events_reset(CvmEventQueue *queue);
#endif
