/** @file
 * @brief Serve a remote debugger using byte stream callbacks.
 */
#ifndef CVM_AGENT_H
#define CVM_AGENT_H
#define AGENT_STOPS 32
#define BATCH 256
#include "../debug.h"
/** Byte streams for the debug agent. read returns -1 on EOF, write and
   flush return negative on error. The caller owns the VM and image. */
typedef struct {
  void *context;
  int (*read)(void *);
  int (*write)(int, void *);
  int (*flush)(void *);
  int failed;
  /** Optional device timing barrier. Negative means the host disconnected. */
  int (*wait)(void *);
} CvmLink;
/** Serve a single session. Reserve the link for protocol bytes.
 * The agent borrows all buffers and uses the stepping interpreter.
 */
int cvm_agent(CvmLink *link, Cvm *vm, const unsigned char *image,
              size_t length);
/** Serve a standard HAL binding and reset its devices for each run. */
int cvm_agent_host(CvmLink *link, Cvm *vm, const unsigned char *image,
                   size_t length, const CvmHost *host, void (*reset)(void *),
                   void *context);
#endif
