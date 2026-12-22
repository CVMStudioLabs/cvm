/** @file Give DBG1 exclusive use of a verified slot until Q or disconnect. */
#include "debugger/agent.h"
#include "session.h"

static int read_link(void *context) {
  (void)context;
  return getchar();
}
static int write_link(int c, void *context) {
  (void)context;
  return putchar(c);
}
static int flush_link(void *context) {
  (void)context;
  return fflush(stdout);
}
static void agent_reset(void *context) { sim_reset(context); }

int monitor_agent(const char *name) {
  CvmLink link = {NULL, read_link, write_link, flush_link, 0, NULL};
  int index = slot_number(&store, name);
  Slot *slot;
  CvmState check;
  if (index < 0 || !slot_valid(name))
    return 2;
  slot = &store.slots[index];
  if (prepare(&check, slot))
    return 2;
  return cvm_agent_host(&link, &vm, slot->image, slot->length, host,
                        agent_reset, &sim)
             ? 125
             : 0;
}
