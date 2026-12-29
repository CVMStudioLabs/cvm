/** @file Cooperative execution and bounded console queues. */
#ifndef MON_SESSION_H
#define MON_SESSION_H
#include "loader.h"
#define RESPONSE 2048
extern char response[RESPONSE];
extern int running;
int monitor_agent(const char *name);
const char *request(int n, char **v);
int active(void);
int cell_session(void);
void tick(void);
void session_reset(void);
const char *start_guest(const char *name);
const char *control(int n, char **v);
#endif
