#ifndef CVM_AGENT_H
#define CVM_AGENT_H
#define AGENT_STOPS 32
#define BATCH 256
#include "../debug.h"
/* Byte streams for the debug agent. read returns -1 on EOF, write and
   flush return negative on error. The caller owns the VM and image. */
typedef struct {
  void *context;
  int (*read)(void *);
  int (*write)(int, void *);
  int (*flush)(void *);
  int failed;
} CvmLink;
int cvm_agent(CvmLink *link, Cvm *vm, const unsigned char *image,
              size_t length);
#endif
