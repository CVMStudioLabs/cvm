static int sum(int n) {
  int copy = n;
  if (!n)
    return 0;
  return sum(n - 1) + copy;
}
int main(void) { return sum(6); }
