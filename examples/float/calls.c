typedef double Real;
static Real power(Real x, int n) {
  if (!n)
    return 1;
  return x * power(x, n - 1);
}
static float half(float x) { return x / 2; }
int main(void) {
  Real (*callback)(Real, int) = power;
  return callback(half(3), 3) != 3.375 || power(2, 5) != 32;
}
