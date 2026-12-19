#ifndef CVM_OPT_H
#define CVM_OPT_H
#include "cvm.h"
#include "isa.h"
typedef struct Record Record;
struct Record {
  int op;
  Word a, b, c;
  char *label, *file, *function;
  int line;
  struct Node *site; /* Identifier for a definition or relocation. */
  Record *next;
};
/* Internal markers, never serialized as instructions. */
enum { LABEL = -1, RESIDENT = -2, OMIT = -3, DEBUG_RECORD = -4 };
void optimize(Record *entry, int count, int compact);
#endif
