int main(void) {
  long double x = 1e-2L;
  double y = 4294967296.125;
  if (sizeof x != 8 || x * 100 != 1)
    return 1;
  if (y++ != 4294967296.125)
    return 2;
  y /= 2;
  return y - 2147483648.0 != .5625;
}
