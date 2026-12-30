/** @file Exercise zero initialization of a reused 1 KiB local array. */

/** Verify that the previous iteration's write is cleared on each entry. */
int main(void) {
  unsigned int i, total = 0;
  for (i = 0; i < 20000; ++i) {
    unsigned int words[256] = {0};
    total += words[0];
    words[0] = i + 1;
    total += words[0];
  }
  return total;
}
