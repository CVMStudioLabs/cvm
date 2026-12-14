/* A reproducible sequence of unsigned 32-bit operations. */
int main(void) {
  unsigned int i, x = 1;
  for (i = 0; i < 500000; ++i)
    x = x * 1664525U + 1013904223U;
  return x;
}
