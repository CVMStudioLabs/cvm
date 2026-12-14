int main(void) {
  int a = 1, b = 2, i = 6;
again:
  if (--i) {
    int prev = a;
    a = b;
    b += prev;
    goto again;
  }
  return b;
}
