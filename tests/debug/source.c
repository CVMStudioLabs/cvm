static int total = 3;

static int add(int n) {
  int value = n + total;
  return value;
}

int main(void) {
  int x = 4;
  x = add(x);
  return x;
}
