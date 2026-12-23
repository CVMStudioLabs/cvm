#ifndef CVM_VALUES_H
#define CVM_VALUES_H
#include "../debug.h"
typedef struct DType DType;
typedef struct Member Member;
struct Member {
  char name[512];
  Word offset;
  DType *type;
  Member *next;
};
struct DType {
  char kind;
  Word size, uns, unit, id;
  DType *base, *next;
  Member *fields;
};
typedef struct {
  DType *type;
  Word address, value;
  double number;
} DValue;
typedef struct {
  CvmState *state;
  Word frame, pc, sp;
} View;
int value_record(Word pc, Word unit, char kind, char *text);
void values_free(void);
int value_lookup(View *v, const char *name, DValue *out);
int value_set_real(View *v, DValue *x, const char *text);
int value_number(View *v, DValue x, double *out);
int value_read(View *v, DValue *x);
void value_show(View *v, DValue x);
void value_type(DType *t);
void values_list(View *v, char group);
void values_preview(View *v, void (*row)(void *, const char *), void *context);
Word local_end(View *v, Word address);
#endif
