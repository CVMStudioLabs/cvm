#ifndef CVM_EXPR_H
#define CVM_EXPR_H
#include "values.h"
/* Temporary expression types remain valid until the next evaluation. */
int evaluate(View *v, const char *text, int assign, DValue *out);
#endif
