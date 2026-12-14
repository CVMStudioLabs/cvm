/* Two different accesses into a 1 KiB circular buffer. */
int main(void) {
  unsigned int i, x = 1, a[256] = {0};
  for (i = 0; i < 250000; ++i) {
    a[i & 255] += i;
    x += a[(i + 3) & 255];
  }
  return x;
}
