#ifndef CVM_TEST_CELLS_H
#define CVM_TEST_CELLS_H
#include "fixture.h"
/* Encode independently of the linker. The fixture reserves instruction 0. */
static void cell(Word op, Word a, Word b, Word c) {
  image[3] = '2';
  put_word(image + 32 + 4 * pc++, op | a << 8 | b << 16 | c << 24);
  put_word(image + 12, pc);
}
#define SIZE2 (36u + 4 * pc)
#define FAIL2(s) CHECK(expect(SIZE2, s, 0) == 0)
#define OK2(v) CHECK(expect(SIZE2, NULL, v) == 0)

#endif
