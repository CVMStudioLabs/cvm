/** @file
 * @brief Portable execution API and caller-owned memory buffers.
 */
#ifndef CVM_H
#define CVM_H
#include "cvm_version.h"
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
/** SDK version compiled into the linked interpreter. */
const char *cvm_version(void);

/** Saved caller state. Allocate one entry per supported nested call. */
typedef struct {
  Word pc, base, count, sp, dest;
} Frame;
/** Storage and console callbacks supplied by the embedding application.
 * Memory sizes count bytes. Register and frame capacities count elements.
 * Keep buffers disjoint and valid throughout execution. Input returns a
 * byte or a negative value for EOF. Output returns a negative value on error.
 * Read result only after a successful halt.
 */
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
/** A native callback may end the guest with its result as the exit status. */
#define CVM_NATIVE_HALT 17238
/** Optional, caller-owned bindings. Native IDs index the table directly.
   Callbacks return zero on success or CVM_NATIVE_HALT to finish the guest. Guest addresses are always numeric. */
typedef struct {
  Word arity;
  int (*call)(void *context, const Word *args, Word *result);
} CvmNative;

typedef struct {
  Word first, last; /** Inclusive byte addresses, sorted and disjoint. */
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

/** Run to completion with optional native services and memory regions.
 * @param vm Private execution buffers and I/O callbacks.
 * @param image Immutable CVM1 or CVM2 image.
 * @param length Number of accessible image bytes.
 * @param host Optional binding table kept valid until the call returns.
 * @return NULL on success or a static diagnostic on failure.
 * @see cvm_start_host, cvm_slice
 */
const char *cvm_run_host(Cvm *vm, const unsigned char *image, size_t length,
                         const CvmHost *host);
/** Returns NULL on success, or a static diagnostic. Image remains caller-owned.
 */
const char *cvm_run(Cvm *vm, const unsigned char *image, size_t length);
#endif
