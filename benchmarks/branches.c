/** @file Exercise a three-way decision on a changing input. */

/** Accumulate a weighted count of samples in three ranges. */
int main(void) {
  int i, sample = 1, total = 0;
  for (i = 0; i < 250000; ++i) {
    sample = sample * 17 % 65521;
    if (sample < 20000)
      total += 1;
    else if (sample < 40000)
      total += 3;
    else
      total += 7;
  }
  return total;
}
