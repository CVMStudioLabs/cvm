/** @file Exercise register operands with a changing multiplier and addend. */

/** Return the low 32 bits after 250,000 multiply-add steps. */
int main(void) {
  unsigned int i, x = 1;
  for (i = 1; i <= 250000; ++i)
    x = x * i + i;
  return x;
}
