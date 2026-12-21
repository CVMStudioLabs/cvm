/** @file Bounded monitor shell. All state belongs to the caller. */
#ifndef CVM_MONITOR_H
#define CVM_MONITOR_H
#define MON_LINE 640
#define MON_ARGS 5
typedef int (*MonDispatch)(void *, int, char **);
typedef struct {
  void *context;
  MonDispatch dispatch;
  char line[MON_LINE];
  unsigned used;
  int invalid;
} Monitor;
enum { MON_MORE, MON_OK, MON_BAD, MON_QUIT };
/** Feed a byte. CR and LF delimit lines. Invalid lines are drained in full. */
int mon_feed(Monitor *monitor, int byte);
/** Parse a writable, terminated command. Only the verb is case folded. */
int mon_command(Monitor *monitor, char *line);
#endif
