#ifndef CVM_H
#define CVM_H
#include <limits.h>
#include <stddef.h>
#if CHAR_BIT != 8
#error CVM requires eight-bit bytes
#endif
#if UINT_MAX == 4294967295UL
typedef unsigned int Word;
#elif ULONG_MAX == 4294967295UL
typedef unsigned long Word;
#else
#error CVM requires an unsigned 32-bit integer type
#endif
typedef struct {
  Word pc, base, count, sp, dest;
} Frame;
typedef struct {
  unsigned char *memory;
  Word memory_size;
  Word *regs;
  Word register_count;
  Frame *frames;
  Word frame_count;
  int (*input)(void *);
  int (*output)(int, void *);
  void *context;
  Word result;
} Cvm;
/* Returns NULL on success, or a static diagnostic. Image remains caller-owned.
 */
const char *cvm_run(Cvm *vm, const unsigned char *image, size_t length);
#endif
