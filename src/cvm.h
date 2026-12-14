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
/* Optional, caller-owned bindings. Native IDs index the table directly.
   Callbacks return zero on success. Guest addresses are always numeric. */
typedef struct {
  Word arity;
  int (*call)(void *context, const Word *args, Word *result);
} CvmNative;

typedef struct {
  Word first, last; /* Inclusive byte addresses, sorted and disjoint. */
  int (*read)(void *context, Word address, Word width, Word *value);
  int (*write)(void *context, Word address, Word width, Word value);
} CvmRegion;

typedef struct {
  void *context;
  const CvmNative *natives;
  Word native_count;
  const CvmRegion *regions;
  Word region_count;
} CvmHost;

const char *cvm_run_host(Cvm *vm, const unsigned char *image, size_t length,
                         const CvmHost *host);
/* Returns NULL on success, or a static diagnostic. Image remains caller-owned.
 */
const char *cvm_run(Cvm *vm, const unsigned char *image, size_t length);
#endif
