/** @file
 * @brief First-fit guest arena. Sizes include the header and count words.
 * The low bit marks an allocation. All block sizes are even.
 */
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#ifndef CVM_HEAP_WORDS
#define CVM_HEAP_WORDS 65536
#endif
static unsigned heap[CVM_HEAP_WORDS];

static unsigned block_size(unsigned i) { return heap[i] & ~1u; }

/* Absorb consecutive free neighbours while looking for space. */
static unsigned merge(unsigned i) {
  unsigned end = i + block_size(i);
  while (end < CVM_HEAP_WORDS && !(heap[end] & 1))
    end += block_size(end);
  heap[i] = end - i;
  return end - i;
}

static void reserve(unsigned i, unsigned words) {
  unsigned size = block_size(i);
  if (size > words)
    heap[i + words] = size - words;
  heap[i] = words | 1;
}

static unsigned needed(size_t bytes) {
  if (!bytes || bytes > (CVM_HEAP_WORDS - 1) * 4u)
    return 0;
  return ((bytes + 3) / 4 + 2) & ~1u;
}

void *malloc(size_t bytes) {
  unsigned words = needed(bytes);
  unsigned i = 0;
  if (!heap[0])
    heap[0] = CVM_HEAP_WORDS;
  if (words) {
    while (i < CVM_HEAP_WORDS) {
      if (!(heap[i] & 1) && merge(i) >= words) {
        reserve(i, words);
        return &heap[i + 1];
      }
      i += block_size(i);
    }
  }
  if (bytes)
    errno = ENOMEM;
  return NULL;
}

void free(void *p) {
  unsigned *header;
  if (!p)
    return;
  header = (unsigned *)p - 1;
  *header &= ~1u;
}

void *calloc(size_t count, size_t size) {
  unsigned char *p;
  size_t i;
  if (size && count > UINT_MAX / size) {
    errno = ENOMEM;
    return NULL;
  }
  p = malloc(count * size);
  if (p)
    for (i = 0; i < count * size; i++)
      p[i] = 0;
  return p;
}

void *realloc(void *p, size_t bytes) {
  unsigned i, words, old;
  void *next;
  if (!p)
    return malloc(bytes);
  if (!bytes) {
    free(p);
    return NULL;
  }
  words = needed(bytes);
  if (!words) {
    errno = ENOMEM;
    return NULL;
  }
  i = (unsigned *)p - heap - 1;
  old = block_size(i);
  if (merge(i) >= words) {
    reserve(i, words);
    return p;
  }
  reserve(i, old);
  next = malloc(bytes);
  if (next) {
    memcpy(next, p, (old - 1) * 4);
    free(p);
  }
  return next;
}
