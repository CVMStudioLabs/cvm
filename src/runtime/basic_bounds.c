/** @file Array subscript validation for CVM BASIC. */
#include <stdlib.h>
#include <stdio.h>
/** Check before computing any address, including negative subscripts. */
int cvm_b_index(unsigned index, unsigned size) {
  if (index >= size) {
    puts("BASIC array index out of bounds");
    abort();
  }
  return index;
}
