#ifndef CVM_REMOTE_H
#define CVM_REMOTE_H
#include "agent.h"
#include <stdio.h>
typedef struct {
  CvmLink link;
  FILE *in, *out;
  char error[128];
  int timeout, studio;
  unsigned char outgoing[256];
  size_t queued;
  unsigned char buffer[4096];
  size_t index, length;
} Remote;
int remote_open(Remote *r, const char *tx, const char *rx, CvmState *s,
                const unsigned char *image, size_t length);
int remote_run(Remote *r, CvmState *s, Word *steps, const Word *points,
               Word count);
int remote_write(Remote *r, Cvm *vm, Word offset, Word size);
void remote_close(Remote *r);
#endif
