/** @file MON1 serial request/reply framing for a single owner. */
#ifndef MON_WIRE_H
#define MON_WIRE_H
#include "monitor.h"
typedef const char *(*Request)(int, char **);
int wire_request(int n, char **v, Request request);
void wire_reset(void);
void wire_bad(void);
#endif
