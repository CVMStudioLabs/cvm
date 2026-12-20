#ifndef CVM_IR_H
#define CVM_IR_H
#include "cvm.h"
#include "isa.h"
#include <stdio.h>
#define CVM_IR_VERSION 1
typedef struct Record Record;
struct Record {
  int op;
  Word a, b, c;
  char *label, *file, *function;
  int line;
  const char *path; /* Binding location, independent of the stepping map. */
  int row, column;
  Record *next;
};
/* Internal markers, never serialized as instructions. */
enum { LABEL = -1, RESIDENT = -2, OMIT = -3, DEBUG_RECORD = -4 };
/** Serialize a chain after writing the object header and data records. */
int cvm_ir_write(FILE *stream, const Record *first, int debug);
/** Optimize one terminated function chain beginning with ENTER. */
void cvm_ir_optimize(Record *entry, int count, int compact);
#endif
