int main(void) {
  int n = 3;
again:
  if (--n)
    goto again;
  return n;
}
