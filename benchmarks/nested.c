/** @file Repeated nested calls of three different arities. */

/** Return a fixed offset. */
static int bias(void) { return 3; }

/** Double one input. */
static int twice(int x) { return x * 2; }

/** Add two evaluated arguments. */
static int combine(int x, int y) { return x + y; }

/** Sum 30,000 odd numbers starting at three. */
int main(void) {
  int total = 0, i;
  for (i = 0; i < 30000; ++i)
    total += combine(twice(i), bias());
  return total;
}
