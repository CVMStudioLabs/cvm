int main(void) {
  int i, sum = 0;
  for (i = 0; i < 6; ++i) {
    if (i % 2)
      continue;
    sum += i;
  }
  return sum;
}
