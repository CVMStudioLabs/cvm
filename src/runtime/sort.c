/** @file
 * @brief Iterative heapsort keeps VM stack consumption independent of input
 * size.
 */
#include <limits.h>
#include <stdlib.h>
typedef int (*Compare)(const void *, const void *);

static void swap(unsigned char *a, unsigned char *b, size_t size) {
  while (size--) {
    unsigned char c = *a;
    *a++ = *b;
    *b++ = c;
  }
}

static void sift(unsigned char *p, size_t root, size_t count, size_t size,
                 Compare cmp) {
  while (root < count / 2) {
    size_t child = root * 2 + 1;
    if (child + 1 < count && cmp(p + child * size, p + (child + 1) * size) < 0)
      child++;
    if (cmp(p + root * size, p + child * size) >= 0)
      break;
    swap(p + root * size, p + child * size, size);
    root = child;
  }
}

void qsort(void *base, size_t count, size_t size, Compare cmp) {
  unsigned char *p = base;
  size_t i = count / 2;
  if (!size || count > UINT_MAX / size)
    return;
  while (i)
    sift(p, --i, count, size, cmp);
  while (count > 1) {
    count--;
    swap(p, p + count * size, size);
    sift(p, 0, count, size, cmp);
  }
}

void *bsearch(const void *key, const void *base, size_t count, size_t size,
              Compare cmp) {
  const unsigned char *p = base;
  if (!size || count > UINT_MAX / size)
    return NULL;
  while (count) {
    size_t mid = count / 2;
    const unsigned char *item = p + mid * size;
    int result = cmp(key, item);
    if (!result)
      return (void *)item;
    if (result < 0)
      count = mid;
    else {
      p = item + size;
      count -= mid + 1;
    }
  }
  return NULL;
}
