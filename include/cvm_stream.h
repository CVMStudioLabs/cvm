#ifndef CVM_STREAM_H
#define CVM_STREAM_H
/* CVM_FILE takes an operation, a handle and two operation-specific words. */
#define CVM_FILE 17
#define CVM_FLUSH 0
#define CVM_PUTC 1
#define CVM_OPEN 2
#define CVM_CLOSE 3
#define CVM_GETC 4
#define CVM_SEEK 5
#define CVM_TELL 6
#define CVM_REMOVE 7
#define CVM_RENAME 8
#define CVM_TEMP 9
#define CVM_BUFFER 10
#define CVM_CLEAR 11
#define CVM_STREAM_COUNT 16
#endif
