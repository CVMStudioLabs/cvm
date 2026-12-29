/** @file
 * @brief Resumable execution and side-effect-free instruction decoding.
 */
#ifndef CVM_DEBUG_H
#define CVM_DEBUG_H
#include "cvm.h"

typedef enum { CVM_READY, CVM_HALTED, CVM_TRAPPED } CvmStatus;
typedef struct {
  Word op, a, b, c;
} CvmInstruction;

/** Caller-owned. Treat fields as read-only between calls. The image and
   VM buffers must remain valid for the entire session. */
typedef struct {
  Cvm *vm;
  const CvmHost *host;
  const unsigned char *code, *table;
  Word size, wide, stride;
  Word pc, sp, base, count, depth, nargs;
  int entering;
  CvmStatus status;
  const char *error;
} CvmState;

/** Start a session with no host services. */
CvmStatus cvm_start(CvmState *state, Cvm *vm, const unsigned char *image,
                    size_t length);
/** Load initial data and prepare the entry PC. Retain the image, VM and host until execution ends. */
CvmStatus cvm_start_host(CvmState *state, Cvm *vm, const unsigned char *image,
                         size_t length, const CvmHost *host);
/** Verify a new entry before updating RAM. The caller guarantees that
 * prefix bytes belong to unchanged data symbols in the new image.
 * On rejection neither the caller's context nor guest RAM changes. */
const char *cvm_start_cell(CvmState *state, Cvm *vm, const unsigned char *image,
                           size_t length, const CvmHost *host, Word prefix);
/** Attempt one instruction. A halted or trapped session stays unchanged. */
CvmStatus cvm_step(CvmState *state);
/** Run up to budget instructions. A ready result permits another slice.
 *  executed may be NULL. An instruction that traps counts as one attempt. */
CvmStatus cvm_slice(CvmState *state, Word budget, Word *executed);
/** Inspect a freshly started session before executing guest code.
 *  Returns NULL on success or a static diagnostic. */
const char *cvm_verify(const CvmState *state);
/** Also return the missing service ID on an unbound native function. */
const char *cvm_verify_service(const CvmState *state, Word *service);
/** NULL on success. Decoding never changes the execution state. */
const char *cvm_decode(const CvmState *state, Word pc, CvmInstruction *out);
#endif
