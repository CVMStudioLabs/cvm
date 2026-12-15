struct Pair { int a; unsigned short b; };
int main(void) {
  struct Pair pair = {3, 9};
  int array[3] = {2, 4, 6};
  struct Pair *p = &pair;
  int x = 1;
  {
    int x = 7;
    pair.a = x;
  }
  return x + pair.a;
}
