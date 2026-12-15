#ifndef CVM_CHECKSUM_H
#define CVM_CHECKSUM_H
#include "cvm.h"

/** Compute the version 1 image fingerprint over the serialized bytes.
 *  This detects accidental mismatches and does not authenticate an image. */
static Word cvm_checksum(const unsigned char *image, size_t length) {
  Word hash = 2166136261UL;
  while (length--)
    hash = (hash ^ *image++) * (Word)16777619;
  return hash;
}
#endif
