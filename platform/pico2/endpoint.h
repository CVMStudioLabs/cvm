/** @file Single-owner USB shell lifecycle. */
#ifndef CVM_ENDPOINT_H
#define CVM_ENDPOINT_H
/** Raw DBG1 transport supplied by the board or test peer. */
int debug_read(void *context);
int debug_write(int c, void *context);
int debug_flush(void *context);
int debug_wait(void *context);
void endpoint_feed(int c);
void endpoint_disconnect(void);
#endif
