int main(void) {
  int n = 0, i, sum = 0;
  for (i = 0; i < 10; i++) {
    int ok = (i % 2 && ++n) || (i == 4);
    sum += ok ? i : -i;
  }
  return sum + n;
}
