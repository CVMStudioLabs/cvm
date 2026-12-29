/** @file Measure repeated call chains separately from branching Fibonacci. */

/** Sum the integers from n down to zero, adding on the return path. */
static unsigned int sum(unsigned int n) {
  if (!n)
    return 0;
  return n + sum(n - 1);
}

/** Exercise the same depth repeatedly with a predictable result. */
int main(void) {
  unsigned int i, total = 0;
  for (i = 0; i < 20000; ++i)
    total += sum(16);
  return total;
}
