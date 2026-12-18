int main(void) {
  double x = -0.0;
  if (x || !(-1.0f) || x != 0)
    return 1;
  while (x < 2)
    x++;
  if (!(x >= 2 && x <= 2 && x > -1.5f))
    return 2;
  if ((x ? 2 : 1.5) != 2.0 || (!x ? 3.0 : 2) != 2)
    return 3;
  x = 0.0 / x;
  x = x / x;
  return x == x || x <= 0 || x > 1 || !x;
}
