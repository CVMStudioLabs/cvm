/** @file
 * @brief Execution counters for measuring register, stack and frame demand.
 */
#ifndef CVM_PROFILE_H
#define CVM_PROFILE_H
#include "cvm.h"
#include "isa.h"

/** Supply a zeroed profile for each run. Optional pc_counts has pc_capacity
   entries. Counters saturate instead of wrapping on long-running programs. */
typedef struct {
  unsigned long instructions, opcodes[LAST_OPCODE + 1];
  unsigned long *pc_counts;
  Word pc_capacity;
  Word registers, stack_bytes, frames;
} CvmProfile;
const char *cvm_run_profile(Cvm *vm, const unsigned char *image, size_t length,
                            CvmProfile *profile);
const char *cvm_run_profile_host(Cvm *vm, const unsigned char *image,
                                 size_t length, CvmProfile *profile,
                                 const CvmHost *host);
#endif
