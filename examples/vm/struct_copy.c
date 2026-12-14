struct s {
  int a[5];
};
struct s inc(struct s x) {
  x.a[1]++;
  return x;
}
int main(void) {
  struct s x = {{1, 2, 3, 4, 5}}, y;
  y = inc(x);
  return y.a[1] * 10 + x.a[1];
}
