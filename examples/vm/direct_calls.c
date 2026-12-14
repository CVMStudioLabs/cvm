static int seed(void) { return 7; }
static int advance(int x) {
  x += 3;
  return x < 8 ? x : x * 2;
}
static int sum(int x, int y) { return x + y; }
int main(void) { return sum(advance(seed()), advance(2)); }
