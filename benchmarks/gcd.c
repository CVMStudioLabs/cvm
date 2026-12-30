/** @file Variable-trip loops with integer remainder. */

/** Sum greatest common divisors using Euclid's algorithm. */
int main(void) {
  int i, a, b, r, total = 0;
  for (i = 1; i <= 40000; ++i) {
    a = 65535;
    b = i;
    while (b) {
      r = a % b;
      a = b;
      b = r;
    }
    total += a;
  }
  return total;
}
